/* Загрузка эталонной базы. Только этот файл знает файловые и рабочие
 * типы параметров. Восстановление из NVM выполняется отдельно. */
#include "params-lib-manager-internal.h"
#include "params-lib-param-image.h"
#include "params-lib-internal.h"
#include "prl-memory.h"

#include <ose.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Защитный бюджет на одну загрузку до проверки CRC. Подобрать по проекту.
 * Ограничиваем и файл (включая padding), и размер общего региона. */
#ifndef PRL_PARAMS_MAX_BYTES
#define PRL_PARAMS_MAX_BYTES (8UL * 1024UL * 1024UL)
#endif

/* В файле всегда структура из 8 слов, затем дескрипторы по 8 байт.
 * Поле crc расположено по смещению 28, как в tools/patch_crc.py. */
_Static_assert(sizeof(PRL_PARAMS_IMAGE_HEADER) == 32U, "Unexpected header ABI");
_Static_assert(offsetof(PRL_PARAMS_IMAGE_HEADER, crc) == 28U, "CRC field moved");
_Static_assert(sizeof(PRL_PARAM_IMAGE_DESC_T) == 8U, "Unexpected file descriptor ABI");
_Static_assert(sizeof(PRL_PARAM_ID_T) == 2U, "Revisit ID limit");
_Static_assert(SIZE_MAX >= UINT32_MAX, "At least 32-bit size_t required");
_Static_assert(PRL_PARAMS_MAX_BYTES <= UINT32_MAX, "Image size is 32-bit");

/* Только для расчёта размещения в RAM. В ctx поля со смещениями не нужны. */
typedef struct {
    size_t descs_offset;
    size_t data_offset;
    size_t total_size;
    size_t alignment;
} PRL_PARAMS_LAYOUT_T;

/* Только менеджер сопоставляет ошибки общего reader со статусами PRL. */
static PRL_MGR_STATUS_T read_status(PRL_READER_STATUS_T error)
{
    if ((error == PRL_READER_ERR_EOF) || (error == PRL_READER_ERR_SIZE)) {
        return PRL_MGR_ERR_TRUNCATED;
    }
    return (error == PRL_READER_OK) ? PRL_MGR_OK : PRL_MGR_ERR_READ;
}

static PRL_MGR_STATUS_T load_header(PRL_READER_T *reader,
                                    PRL_PARAMS_IMAGE_HEADER *header)
{
    /* crc — последнее поле. Читаем его без обновления контрольной суммы.
     * Пишем через байтовый указатель, поскольку заголовок упакован. */
    const size_t prefix = offsetof(PRL_PARAMS_IMAGE_HEADER, crc);
    unsigned char *bytes = (unsigned char *)header;
    PRL_READER_STATUS_T error = prl_reader_read(reader, bytes, prefix);
    if (error == PRL_READER_OK) {
        error = prl_reader_read_raw(reader, &bytes[prefix], sizeof(header->crc));
    }
    if (error != PRL_READER_OK) {
        return read_status(error);
    }

    /* Пока CRC неизвестен, ограничиваем объём работы и размеры секций.
     * 0xFFFF зарезервирован для начала итерации. Последний ID равен count-1. */
    if ((header->magic != PRL_PARAMS_SIGNATURE) ||
        (header->total_size > PRL_PARAMS_MAX_BYTES) ||
        (header->desc_count == 0U) || (header->desc_count > UINT16_MAX) ||
        (header->data_size == 0U)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Смещения секций абсолютные от начала файла. Возможны отступы.
     * Считаем в 64 битах, чтобы не завернуть сумму на 32-битном PowerPC. */
    const uint64_t desc_end = (uint64_t)header->desc_offset +
        (uint64_t)header->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T);
    const uint64_t data_end = (uint64_t)header->data_offset + header->data_size;
    if ((header->total_size != reader->size) ||
        (header->desc_offset < sizeof(*header)) ||
        (header->data_offset < sizeof(*header)) ||
        (desc_end > header->total_size) || (data_end > header->total_size) ||
        ((desc_end > header->data_offset) && (data_end > header->desc_offset))) {
        return PRL_MGR_ERR_IMAGE;
    }
    return PRL_MGR_OK;
}

/* alignment положителен и является степенью двойки. Здесь и далее
 * промежуточные размеры заведомо помещаются в uint64_t при данном ABI. */
static uint64_t align_up(uint64_t value, uint64_t alignment)
{
    const uint64_t mask = alignment - 1U;
    return (value + mask) & ~mask;
}

static PRL_MGR_STATUS_T calc_layout(const PRL_PARAMS_IMAGE_HEADER *header,
                                   PRL_PARAMS_LAYOUT_T *layout)
{
    const uint32_t align = header->data_align;
    if ((align == 0U) || ((align & (align - 1U)) != 0U) ||
        (align > PRL_PARAMS_MAX_BYTES)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* RAM: [контекст][отступ][рабочие дескрипторы][отступ][данные].
     * В RAM появился updated_at, поэтому файловые смещения здесь неприменимы. */
    const uint64_t descs = align_up(sizeof(PRL_PARAMS_CONTEXT_T),
                                    _Alignof(PRL_PARAM_DESC_T));
    const uint64_t descs_size = (uint64_t)header->desc_count * sizeof(PRL_PARAM_DESC_T);
    const uint64_t data = align_up(descs + descs_size, align);
    const uint64_t total = data + header->data_size;
    if (total > PRL_PARAMS_MAX_BYTES) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Одного выравнивания смещений недостаточно. Сама база тоже должна
     * удовлетворять самому строгому из трёх требований. */
    size_t base_align = _Alignof(PRL_PARAMS_CONTEXT_T);
    if (base_align < _Alignof(PRL_PARAM_DESC_T)) {
        base_align = _Alignof(PRL_PARAM_DESC_T);
    }
    if (base_align < align) {
        base_align = align;
    }

    layout->descs_offset = (size_t)descs;
    layout->data_offset = (size_t)data;
    layout->total_size = (size_t)total;
    layout->alignment = base_align;
    return PRL_MGR_OK;
}

static PRL_MGR_STATUS_T load_descs(PRL_READER_T *reader,
                                   PRL_PARAMS_CONTEXT_T *ctx)
{
    /* Порядок в файле задаёт ID. Смещения внутри data могут идти вразнобой.
     * Доверяем генератору в отношении срезов и начальных флагов. */
    for (uint32_t id = 0U; id < ctx->desc_count; ++id) {
        PRL_PARAM_IMAGE_DESC_T src;
        const PRL_READER_STATUS_T error = prl_reader_read(reader, &src, sizeof(src));
        if (error != PRL_READER_OK) {
            return read_status(error);
        }

        /* CRC уже учёл исходные 8 байт. updated_at существует только в RAM. */
        ctx->descs[id] = (PRL_PARAM_DESC_T){
            .offset = src.offset,
            .info = {
                .size = src.size,
                .flags = src.flags,
                .updated_at = 0U
            }
        };
    }
    return PRL_MGR_OK;
}

/* Порядок задаётся двумя смещениями. После load_header известно, что
 * области не пересекаются и полностью помещаются в файл. */
static PRL_MGR_STATUS_T load_payload(PRL_READER_T *reader,
                                     const PRL_PARAMS_IMAGE_HEADER *header,
                                     PRL_PARAMS_CONTEXT_T *ctx)
{
    const bool descs_first = header->desc_offset < header->data_offset;
    for (unsigned int i = 0U; i < 2U; ++i) {
        const bool descs = (i == 0U) ? descs_first : !descs_first;
        const uint32_t offset = descs ? header->desc_offset : header->data_offset;
        if (offset < reader->bytes_read) {
            return PRL_MGR_ERR_IMAGE;
        }
        const PRL_READER_STATUS_T error = prl_reader_skip(reader, offset - reader->bytes_read);
        if (error != PRL_READER_OK) {
            return read_status(error);
        }

        /* Обе области выделены заранее, поэтому данные можно читать первыми. */
        const PRL_MGR_STATUS_T status = descs
            ? load_descs(reader, ctx)
            : read_status(prl_reader_read(reader, ctx->data, header->data_size));
        if (status != PRL_MGR_OK) {
            return status;
        }
    }

    /* Только после двух секций разрешено дочитать хвост и сравнить CRC. */
    uint32_t actual;
    const PRL_READER_STATUS_T error = prl_reader_finish(reader, &actual);
    if (error != PRL_READER_OK) {
        return read_status(error);
    }
    return (actual == header->crc) ? PRL_MGR_OK : PRL_MGR_ERR_CRC;
}

PRL_MGR_STATUS_T prl_mgr_load_params_bin(PRL_READER_T *reader)
{
    PRL_PARAMS_IMAGE_HEADER header;
    PRL_PARAMS_LAYOUT_T layout;

    /* Сначала читаем заголовок. До расчёта layout общая память не нужна. */
    PRL_MGR_STATUS_T status = load_header(reader, &header);
    if (status != PRL_MGR_OK) {
        return status;
    }
    status = calc_layout(&header, &layout);
    if (status != PRL_MGR_OK) {
        return status;
    }

    /* Единственная аллокация. Проверяем базу до первого типизированного доступа. */
    void *region = prl_shared_alloc(layout.total_size, layout.alignment);
    if (region == NULL) {
        return PRL_MGR_ERR_MEMORY;
    }
    if (((uintptr_t)region % layout.alignment) != 0U) {
        prl_shared_free(region);
        return PRL_MGR_ERR_MEMORY;
    }

    /* ctx расположен по адресу региона. В ENV передаётся сам ctx, не &ctx. */
    PRL_PARAMS_CONTEXT_T *ctx = region;
    uint8_t *base = region;
    ctx->descs = (PRL_PARAM_DESC_T *)&base[layout.descs_offset];
    ctx->data = &base[layout.data_offset];
    ctx->desc_count = header.desc_count;

    status = load_payload(reader, &header, ctx);
    if (status == PRL_MGR_OK) {
        /* Единственная точка публикации. Ненулевой OSBOOLEAN означает успех. */
        const OSBOOLEAN ok = set_envp(0, PRL_PARAMS_CTX_ENV_NAME, ctx);
        if (!ok) {
            status = PRL_MGR_ERR_ENV;
        }
    }

    /* При успехе время жизни региона больше времени жизни загрузчика.
     * Если публикация не удалась, SDK должен оставить ENV без изменений. */
    if (status != PRL_MGR_OK) {
        prl_shared_free(region);
    }
    return status;
}
