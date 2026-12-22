/* Загрузка эталонной базы. Только этот файл знает файловые и рабочие
 * типы параметров. Восстановление из NVM выполняется отдельно. */
#include "params-lib-manager-internal.h"
#include "params-lib-param-image.h"
#include "params-lib-internal.h"

#include <ose.h>
#include <ose_spi/checksum.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Заголовок состоит из 8 слов, файловый дескриптор — из 8 байт.
 * Поле crc расположено по смещению 28, как в tools/patch_crc.py. */
_Static_assert(sizeof(PRL_PARAMS_IMAGE_HEADER) == 32U, "Unexpected header ABI");
_Static_assert(offsetof(PRL_PARAMS_IMAGE_HEADER, crc) == 28U, "CRC field moved");
_Static_assert(sizeof(PRL_PARAM_IMAGE_DESC_T) == 8U, "Unexpected file descriptor ABI");
_Static_assert(sizeof(PRL_PARAM_ID_T) == 2U, "Revisit ID limit");
_Static_assert(SIZE_MAX >= UINT32_MAX, "At least 32-bit size_t required");

/* Сначала в рабочий массив помещается вся таблица из файла. */
_Static_assert(sizeof(PRL_PARAM_DESC_T) >= sizeof(PRL_PARAM_IMAGE_DESC_T),
               "Runtime descriptors must fit the image table");

/* Короткое чтение допустимо. Ноль до конца запроса означает обрыв файла. */
static PRL_MGR_STATUS_T read_exact(int fd, void *dst, size_t size)
{
    unsigned char *out = dst;
    while (size != 0U) {
        const size_t count = (size > (size_t)SSIZE_MAX) ? (size_t)SSIZE_MAX : size;
        const ssize_t n = read(fd, out, count);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return PRL_MGR_ERR_READ;
        }
        if (n == 0) {
            return PRL_MGR_ERR_TRUNCATED;
        }
        out += (size_t)n;
        size -= (size_t)n;
    }
    return PRL_MGR_OK;
}

static PRL_MGR_STATUS_T load_header(int fd, PRL_PARAMS_IMAGE_HEADER *header)
{
    struct stat info;
    int rc;
    do {
        rc = fstat(fd, &info);
    } while ((rc < 0) && (errno == EINTR));
    if ((rc < 0) || !S_ISREG(info.st_mode) || (info.st_size < 0)) {
        return PRL_MGR_ERR_OPEN;
    }

    /* off_t на хосте может быть шире поля total_size. */
    const uint32_t file_size = (uint32_t)info.st_size;
    if ((off_t)file_size != info.st_size) {
        return PRL_MGR_ERR_OPEN;
    }

    const PRL_MGR_STATUS_T status = read_exact(fd, header, sizeof(*header));
    if (status != PRL_MGR_OK) {
        return status;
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
    if ((header->total_size != file_size) ||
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

/* Отступы тоже входят в CRC. Держим в памяти только одну порцию. */
static PRL_MGR_STATUS_T read_padding(int fd, size_t size, uint32_t *crc)
{
    unsigned char buf[128];
    while (size != 0U) {
        const size_t n = (size < sizeof(buf)) ? size : sizeof(buf);
        const PRL_MGR_STATUS_T status = read_exact(fd, buf, n);
        if (status != PRL_MGR_OK) {
            return status;
        }
        *crc = ose_crc32(*crc, buf, (int)n);
        size -= n;
    }
    return PRL_MGR_OK;
}

/* Читаем обе секции по возрастанию смещения, сразу на их места в RAM.
 * Границы и отсутствие пересечений уже проверены в load_header. */
static PRL_MGR_STATUS_T load_payload(int fd, const PRL_PARAMS_IMAGE_HEADER *header,
                                     PRL_PARAMS_CONTEXT_T *ctx)
{
    /* Последнее поле заголовка содержит эталонную CRC и в расчёт не входит. */
    uint32_t crc = ose_crc32(CRC32_INIT, (const unsigned char *)header,
                             (int)offsetof(PRL_PARAMS_IMAGE_HEADER, crc));
    const bool descs_first = header->desc_offset < header->data_offset;
    const size_t desc_bytes = header->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T);
    size_t previous_end = sizeof(*header);

    for (unsigned int i = 0U; i < 2U; ++i) {
        const bool descs = (i == 0U) ? descs_first : !descs_first;
        const size_t offset = descs ? header->desc_offset : header->data_offset;
        const size_t size = descs ? desc_bytes : header->data_size;
        unsigned char *dst = descs ? (unsigned char *)ctx->descs : ctx->data;

        PRL_MGR_STATUS_T status = read_padding(fd, offset - previous_end, &crc);
        if (status != PRL_MGR_OK) {
            return status;
        }

        /* Длина в ose_crc32 имеет тип int. Обычно секция читается целиком. */
        size_t left = size;
        while (left != 0U) {
            const size_t n = (left > INT_MAX) ? INT_MAX : left;
            status = read_exact(fd, dst, n);
            if (status != PRL_MGR_OK) {
                return status;
            }
            crc = ose_crc32(crc, dst, (int)n);
            dst += n;
            left -= n;
        }
        previous_end = offset + size;
    }

    const PRL_MGR_STATUS_T status = read_padding(fd, header->total_size - previous_end, &crc);
    if (status != PRL_MGR_OK) {
        return status;
    }
    return ((crc ^ UINT32_MAX) == header->crc) ? PRL_MGR_OK : PRL_MGR_ERR_CRC;
}

/* Расширяем таблицу на месте с конца. Сначала копируем запись целиком,
 * так как исходная и рабочая записи одного ID могут перекрываться. */
static void expand_descriptors(PRL_PARAMS_CONTEXT_T *ctx)
{
    const unsigned char *raw = (const unsigned char *)ctx->descs;
    for (uint32_t count = ctx->desc_count; count != 0U; --count) {
        const uint32_t id = count - 1U;
        PRL_PARAM_IMAGE_DESC_T src;
        memcpy(&src, raw + id * sizeof(src), sizeof(src));
        ctx->descs[id] = (PRL_PARAM_DESC_T){
            .offset = src.offset,
            .info = {
                .size = src.size,
                .flags = src.flags,
                .updated_at = 0U
            }
        };
    }
}

PRL_MGR_STATUS_T prl_mgr_load_params_bin(int fd)
{
    PRL_PARAMS_IMAGE_HEADER header;

    /* Сначала читаем заголовок. Общая память пока не нужна. */
    PRL_MGR_STATUS_T status = load_header(fd, &header);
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

    status = load_payload(fd, &header, ctx);
    if (status == PRL_MGR_OK) {
        expand_descriptors(ctx);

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
