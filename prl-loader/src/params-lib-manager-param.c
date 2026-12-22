/* Загрузка эталонной базы. Только этот файл знает файловые и рабочие
 * типы параметров. Восстановление из NVM выполняется отдельно. */
#include "params-lib-manager-internal.h"
#include "params-lib-param-image.h"
#include "params-lib-internal.h"

#include <ose.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Заголовок состоит из 8 слов, файловый дескриптор — из 8 байт.
 * Поле crc расположено по смещению 28, как в tools/patch_crc.py. */
_Static_assert(sizeof(PRL_PARAMS_IMAGE_HEADER) == 32U, "Unexpected header ABI");
_Static_assert(offsetof(PRL_PARAMS_IMAGE_HEADER, crc) == 28U, "CRC field moved");
_Static_assert(sizeof(PRL_PARAM_IMAGE_DESC_T) == 8U, "Unexpected file descriptor ABI");
_Static_assert(sizeof(PRL_PARAM_ID_T) == 2U, "Revisit ID limit");
_Static_assert(SIZE_MAX >= UINT32_MAX, "At least 32-bit size_t required");

/* Только менеджер сопоставляет ошибки общего reader со статусами PRL. */
static PRL_MGR_STATUS_T read_status(CRC_READER_STATUS_T error)
{
    if ((error == CRC_READER_ERR_EOF) || (error == CRC_READER_ERR_SIZE)) {
        return PRL_MGR_ERR_TRUNCATED;
    }
    return (error == CRC_READER_OK) ? PRL_MGR_OK : PRL_MGR_ERR_READ;
}

static PRL_MGR_STATUS_T load_header(CRC_READER_T *reader,
                                    PRL_PARAMS_IMAGE_HEADER *header)
{
    /* crc — последнее поле. Читаем его без обновления контрольной суммы.
     * Пишем через байтовый указатель, поскольку заголовок упакован. */
    const size_t prefix = offsetof(PRL_PARAMS_IMAGE_HEADER, crc);
    unsigned char *bytes = (unsigned char *)header;
    CRC_READER_STATUS_T error = crc_reader_read(reader, bytes, prefix);
    if (error == CRC_READER_OK) {
        error = crc_reader_read_raw(reader, &bytes[prefix], sizeof(header->crc));
    }
    if (error != CRC_READER_OK) {
        return read_status(error);
    }

    /* Проверяем основные поля до выделения памяти.
     * 0xFFFF зарезервирован для начала итерации. Последний ID равен count-1. */
    if ((header->magic != PRL_PARAMS_SIGNATURE) ||
        (header->desc_count == 0U) || (header->desc_count > UINT16_MAX) ||
        (header->data_size == 0U)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Сначала проверяем смещения. Длина первой секции ограничена
     * началом второй, длина второй — концом файла. */
    if ((header->total_size != reader->size) ||
        (header->desc_offset < sizeof(*header)) ||
        (header->data_offset < sizeof(*header)) ||
        (header->desc_offset > header->total_size) ||
        (header->data_offset > header->total_size)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* Максимум UINT16_MAX записей по 8 байт. */
    const uint32_t desc_size = header->desc_count * (uint32_t)sizeof(PRL_PARAM_IMAGE_DESC_T);
    const bool descs_first = header->desc_offset < header->data_offset;
    const uint32_t desc_limit = descs_first ? header->data_offset : header->total_size;
    const uint32_t data_limit = descs_first ? header->total_size : header->desc_offset;
    if ((desc_size > desc_limit - header->desc_offset) ||
        (header->data_size > data_limit - header->data_offset)) {
        return PRL_MGR_ERR_IMAGE;
    }
    return PRL_MGR_OK;
}

/* Вызывается для степеней двойки после проверки запаса на отступ. */
static size_t align_up(size_t value, size_t alignment)
{
    const size_t mask = alignment - 1U;
    return (value + mask) & ~mask;
}

static PRL_MGR_STATUS_T load_descs(CRC_READER_T *reader,
                                   PRL_PARAMS_CONTEXT_T *ctx)
{
    /* Порядок в файле задаёт ID. Смещения внутри data могут идти вразнобой.
     * Доверяем генератору в отношении срезов и начальных флагов. */
    for (uint32_t id = 0U; id < ctx->desc_count; ++id) {
        PRL_PARAM_IMAGE_DESC_T src;
        const CRC_READER_STATUS_T error = crc_reader_read(reader, &src, sizeof(src));
        if (error != CRC_READER_OK) {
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
static PRL_MGR_STATUS_T load_payload(CRC_READER_T *reader,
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
        const CRC_READER_STATUS_T error = crc_reader_skip(reader, offset - reader->bytes_read);
        if (error != CRC_READER_OK) {
            return read_status(error);
        }

        /* Обе области выделены заранее, поэтому данные можно читать первыми. */
        const PRL_MGR_STATUS_T status = descs
            ? load_descs(reader, ctx)
            : read_status(crc_reader_read(reader, ctx->data, header->data_size));
        if (status != PRL_MGR_OK) {
            return status;
        }
    }

    /* Только после двух секций разрешено дочитать хвост и сравнить CRC. */
    uint32_t actual;
    const CRC_READER_STATUS_T error = crc_reader_finish(reader, &actual);
    if (error != CRC_READER_OK) {
        return read_status(error);
    }
    return (actual == header->crc) ? PRL_MGR_OK : PRL_MGR_ERR_CRC;
}

PRL_MGR_STATUS_T prl_mgr_load_params_bin(CRC_READER_T *reader)
{
    PRL_PARAMS_IMAGE_HEADER header;

    /* Сначала читаем заголовок. Общая память пока не нужна. */
    PRL_MGR_STATUS_T status = load_header(reader, &header);
    if (status != PRL_MGR_OK) {
        return status;
    }
    const uint32_t align = header.data_align;
    if ((align == 0U) || ((align & (align - 1U)) != 0U)) {
        return PRL_MGR_ERR_IMAGE;
    }

    /* RAM: [ctx][padding][runtime descs][padding][data]. */
    const size_t descs_offset = align_up(sizeof(PRL_PARAMS_CONTEXT_T),
                                         _Alignof(PRL_PARAM_DESC_T));
    /* Проверяем запас до умножения и округления вверх. */
    if (header.desc_count > (SIZE_MAX - descs_offset) / sizeof(PRL_PARAM_DESC_T)) {
        return PRL_MGR_ERR_IMAGE;
    }
    const size_t descs_end = descs_offset + header.desc_count * sizeof(PRL_PARAM_DESC_T);
    if (descs_end > SIZE_MAX - (align - 1U)) {
        return PRL_MGR_ERR_IMAGE;
    }

    const size_t data_offset = align_up(descs_end, align);
    if (header.data_size > SIZE_MAX - data_offset) {
        return PRL_MGR_ERR_IMAGE;
    }
    const size_t total_size = data_offset + header.data_size;

    size_t alignment = _Alignof(PRL_PARAMS_CONTEXT_T);
    if (alignment < _Alignof(PRL_PARAM_DESC_T)) {
        alignment = _Alignof(PRL_PARAM_DESC_T);
    }
    if (alignment < align) {
        alignment = align;
    }

    /* Единственная аллокация. Проверяем базу до первого типизированного доступа. */
    mm_status_t mm_status = 0;
    const OSADDRESS addr = ose_mmap(PRL_PARAMS_REGION, (OSADDRESS)0, total_size,
                                    PRL_PARAMS_ACCESS, PRL_PARAMS_OPTIONS, &mm_status);
    if ((mm_status != 0) || (addr == (OSADDRESS)0)) {
        return PRL_MGR_ERR_MEMORY;
    }

    /* У mmap нет аргумента alignment. Освобождаем по исходному адресу. */
    void *region = (void *)(uintptr_t)addr;
    if (((uintptr_t)region % alignment) != 0U) {
        return (ose_mm_free(addr) == 0) ? PRL_MGR_ERR_MEMORY : PRL_MGR_ERR_FREE;
    }

    /* ctx расположен по адресу региона. В ENV передаётся сам ctx, не &ctx. */
    PRL_PARAMS_CONTEXT_T *ctx = region;
    uint8_t *base = region;
    ctx->descs = (PRL_PARAM_DESC_T *)&base[descs_offset];
    ctx->data = &base[data_offset];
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
    if ((status != PRL_MGR_OK) && (ose_mm_free(addr) != 0)) {
        /* Ошибка отката имеет приоритет над исходной ошибкой. */
        return PRL_MGR_ERR_FREE;
    }
    return status;
}
