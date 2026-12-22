/* Загрузка эталонной базы. Только этот файл знает файловые и рабочие
 * типы параметров. Восстановление из NVM выполняется отдельно. */
#include "loaders.h"
#include "params-lib-param-image.h"
#include "params-lib-internal.h"
#include "prl-crc32.h"
#include "prl-memory.h"
#include "prl-reader.h"

#include <ose.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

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

static PRL_MGR_STATUS_T load_header(PRL_READER_T *reader,
                                    PRL_PARAMS_IMAGE_HEADER *header)
{
    PRL_MGR_STATUS_T status = prl_read_exact(reader->fd, header, sizeof(*header));
    if (status != PRL_MGR_OK) {
        return status;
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
    if ((header->desc_offset < sizeof(*header)) ||
        (desc_end > header->data_offset) || (data_end > header->total_size)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Не принимать дописанный хвост, который не вошёл бы в подсчёт CRC.
     * Подразумевается обычный файл с известным размером. */
    struct stat file_info;
    if (fstat(reader->fd, &file_info) != 0) {
        return PRL_MGR_ERR_READ;
    }
    if ((uintmax_t)file_info.st_size != header->total_size) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Сохраняем эталон в заголовке. Для CRC используем те же байты, что
     * и упаковщик, включая четыре нуля на месте контрольной суммы. */
    const uint32_t expected = header->crc;
    header->crc = 0U;
    reader->crc = prl_crc32_update(0U, header, sizeof(*header));
    header->crc = expected;
    reader->position = sizeof(*header);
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
        const PRL_MGR_STATUS_T status = prl_reader_read(reader, &src, sizeof(src));
        if (status != PRL_MGR_OK) {
            return status;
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

/* Два файловых смещения берём из заголовка. Сам контекст не хранит data_size. */
static PRL_MGR_STATUS_T load_payload(PRL_READER_T *reader,
                                     const PRL_PARAMS_IMAGE_HEADER *header,
                                     PRL_PARAMS_CONTEXT_T *ctx)
{
    PRL_MGR_STATUS_T status = prl_reader_advance(reader, header->desc_offset);
    if (status == PRL_MGR_OK) {
        status = load_descs(reader, ctx);
    }
    if (status == PRL_MGR_OK) {
        status = prl_reader_advance(reader, header->data_offset);
    }
    if (status == PRL_MGR_OK) {
        /* Значения сразу попадают в конечную область общей памяти. */
        status = prl_reader_read(reader, ctx->data, header->data_size);
    }
    if (status == PRL_MGR_OK) {
        /* Учитываем и возможный padding в конце образа. */
        status = prl_reader_advance(reader, header->total_size);
    }
    if ((status == PRL_MGR_OK) && (reader->crc != header->crc)) {
        status = PRL_MGR_ERR_CRC;
    }
    return status;
}

PRL_MGR_STATUS_T prl_mgr_load_params_bin(int fd)
{
    PRL_READER_T reader = { .fd = fd, .crc = 0U, .position = 0U };
    PRL_PARAMS_IMAGE_HEADER header;
    PRL_PARAMS_LAYOUT_T layout;

    /* Сначала читаем заголовок. До расчёта layout общая память не нужна. */
    PRL_MGR_STATUS_T status = load_header(&reader, &header);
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

    status = load_payload(&reader, &header, ctx);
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
