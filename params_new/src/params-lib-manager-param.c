/* Загрузка эталонной базы. Только этот файл знает файловые и рабочие
 * типы параметров. Восстановление из NVM выполняется отдельно. */
#include "params-lib-manager-internal.h"
#include "params-lib-param-image.h"
#include "params-lib-param-internal.h"

#include <ose.h>
#include <ose_spi/checksum.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Путь можно задать при сборке, например -DPRL_PARAMS_PATH='"/bin/params.bin"'. */
#ifndef PRL_PARAMS_PATH
#define PRL_PARAMS_PATH "params.bin"
#endif

#define REGION_ALIGN 4096U

/* Временное состояние одной попытки. В ENV передаётся только ctx.
 * addr сохраняется с момента выделения до публикации или отката. */
typedef struct {
    OSADDRESS addr;
    PRL_PARAMS_CONTEXT_T *ctx;
} SHARED_T;

/* При этих ограничениях таблица даже с максимальным числом ID и
 * отступами помещается в size_t. Размер самих данных проверяем отдельно. */
_Static_assert(SIZE_MAX >= UINT32_MAX, "Need 32-bit size_t");
_Static_assert(sizeof(PRL_PARAMS_CONTEXT_T) <= REGION_ALIGN, "Context ABI");
_Static_assert(sizeof(PRL_PARAM_DESC_T) <= REGION_ALIGN &&
               sizeof(PRL_PARAM_DESC_T) >= sizeof(PRL_PARAM_IMAGE_DESC_T), "Descriptor ABI");

static bool read_header(int fd, PRL_PARAMS_IMAGE_HEADER *header, uint32_t *crc)
{
    if (!prl_mgr_read_exact(fd, (unsigned char *)header, sizeof(*header))) {
        return false;
    }
    /* Последнее поле содержит ожидаемую CRC. Пропускаем его целиком. */
    *crc = ose_crc32(*crc, (const unsigned char *)header,
                     (int)offsetof(PRL_PARAMS_IMAGE_HEADER, crc));
    return true;
}

static bool validate_header(const PRL_PARAMS_IMAGE_HEADER *h, off_t file_size)
{
    if (file_size < 0 || (off_t)(uint32_t)file_size != file_size) {
        return false;
    }
    const uint32_t end = (uint32_t)file_size;
    if (h->magic != PRL_PARAMS_SIGNATURE || !h->desc_count || !h->data_size ||
        !h->data_align || h->data_align > REGION_ALIGN ||
        (h->data_align & (h->data_align - 1U)) != 0U) {
        return false;
    }
    if (h->desc_offset < sizeof(*h) || h->desc_offset > end ||
        h->data_offset < sizeof(*h) || h->data_offset > end) {
        return false;
    }

    /* Первая секция заканчивается до начала второй, вторая до конца файла. */
    const bool first = h->desc_offset < h->data_offset;
    const size_t desc_limit = first ? h->data_offset : end;
    const size_t data_limit = first ? end : h->desc_offset;
    return h->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T) <= desc_limit - h->desc_offset &&
           h->data_size <= data_limit - h->data_offset;
}

/* Читаем блок в RAM. Ограничение порции связано с типом длины в ose_crc32. */
static bool load_data(int fd, unsigned char *dst, size_t size, uint32_t *crc)
{
    while (size != 0U) {
        const size_t n = size > INT_MAX ? INT_MAX : size;
        if (!prl_mgr_read_exact(fd, dst, n)) {
            return false;
        }
        *crc = ose_crc32(*crc, dst, (int)n);
        dst += n;
        size -= n;
    }
    return true;
}

/* Отступы и хвост тоже участвуют в CRC. */
static bool read_padding(int fd, size_t size, uint32_t *crc)
{
    unsigned char buf[128];
    while (size != 0U) {
        const size_t n = size < sizeof(buf) ? size : sizeof(buf);
        if (!load_data(fd, buf, n, crc)) {
            return false;
        }
        size -= n;
    }
    return true;
}

static PRL_MGR_STATUS_T load_descs(int fd, PRL_PARAMS_CONTEXT_T *ctx,
                                   size_t data_size, uint32_t *crc)
{
    unsigned char *raw = (unsigned char *)ctx->descs;
    if (!load_data(fd, raw, ctx->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T), crc)) {
        return PRL_MGR_ERR_FILE_READ;
    }

    /* Расширяем с конца, чтобы сохранить ещё не прочитанные записи. */
    for (uint32_t i = ctx->desc_count; i != 0U; --i) {
        const uint32_t id = i - 1U;
        PRL_PARAM_IMAGE_DESC_T src;
        memcpy(&src, raw + id * sizeof(src), sizeof(src));
        if (src.offset > data_size || src.size > data_size - src.offset) {
            return PRL_MGR_ERR_FORMAT;
        }
        ctx->descs[id] = (PRL_PARAM_DESC_T){
            .offset = src.offset,
            .info = {.size = src.size, .flags = src.flags, .updated_at = 0U}
        };
    }
    return PRL_MGR_OK;
}

static PRL_MGR_STATUS_T load_sections(int fd, const PRL_PARAMS_IMAGE_HEADER *h,
                                      uint32_t file_size, PRL_PARAMS_CONTEXT_T *ctx,
                                      uint32_t *crc)
{
    /* Смещения проверены. Читаем строго вперёд в порядке секций файла. */
    const bool descs_first = h->desc_offset < h->data_offset;
    size_t end = sizeof(*h);
    for (unsigned i = 0U; i < 2U; ++i) {
        const bool descs = (i == 0U) ? descs_first : !descs_first;
        const size_t offset = descs ? h->desc_offset : h->data_offset;
        if (!read_padding(fd, offset - end, crc)) {
            return PRL_MGR_ERR_FILE_READ;
        }

        if (descs) {
            const PRL_MGR_STATUS_T status = load_descs(fd, ctx, h->data_size, crc);
            if (status != PRL_MGR_OK) {
                return status;
            }
            end = offset + h->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T);
        } else {
            if (!load_data(fd, ctx->data, h->data_size, crc)) {
                return PRL_MGR_ERR_FILE_READ;
            }
            end = offset + h->data_size;
        }
    }
    return read_padding(fd, (size_t)file_size - end, crc) ? PRL_MGR_OK : PRL_MGR_ERR_FILE_READ;
}

static PRL_MGR_STATUS_T create_shared(const PRL_PARAMS_IMAGE_HEADER *h,
                                      SHARED_T *shared)
{
    /* В RAM всегда идут контекст, рабочие дескрипторы, данные. */
    const size_t descs_offset = prl_mgr_align_up(
        sizeof(PRL_PARAMS_CONTEXT_T), _Alignof(PRL_PARAM_DESC_T));
    const size_t descs_end = descs_offset + h->desc_count * sizeof(PRL_PARAM_DESC_T);
    const size_t data_offset = prl_mgr_align_up(descs_end, h->data_align);
    if (h->data_size > SIZE_MAX - data_offset) {
        return PRL_MGR_ERR_FORMAT;
    }

    const size_t total_size = data_offset + h->data_size;
    const PRL_MGR_STATUS_T status = prl_mgr_alloc_shared(total_size, &shared->addr);
    if (status != PRL_MGR_OK) {
        return status;
    }

    /* Проверяем базу до первого обращения к типизированным данным. */
    if ((shared->addr % REGION_ALIGN) != 0UL) {
        return PRL_MGR_ERR_MM_ALLOC;
    }

    PRL_PARAMS_CONTEXT_T *ctx = (PRL_PARAMS_CONTEXT_T *)shared->addr;
    ctx->descs = (PRL_PARAM_DESC_T *)(shared->addr + descs_offset);
    ctx->data = (uint8_t *)(shared->addr + data_offset);
    ctx->desc_count = h->desc_count;
    shared->ctx = ctx;
    return PRL_MGR_OK;
}

/* Владельцем файла и региона на всех путях остаётся prl_mgr_init_params(). */
static PRL_MGR_STATUS_T load_params(int fd, SHARED_T *shared)
{
    struct stat st;
    int rc;
    do {
        rc = fstat(fd, &st);
    } while (rc < 0 && errno == EINTR);
    if ((rc < 0) || !S_ISREG(st.st_mode)) {
        return PRL_MGR_ERR_FILE_STAT;
    }

    uint32_t crc = CRC32_INIT;
    PRL_PARAMS_IMAGE_HEADER header;
    if (!read_header(fd, &header, &crc)) {
        return PRL_MGR_ERR_FILE_READ;
    }
    if (!validate_header(&header, st.st_size)) {
        return PRL_MGR_ERR_FORMAT;
    }
    PRL_MGR_STATUS_T status = create_shared(&header, shared);
    if (status != PRL_MGR_OK) {
        return status;
    }

    status = load_sections(fd, &header, (uint32_t)st.st_size, shared->ctx, &crc);
    if ((status == PRL_MGR_OK) && ((crc ^ UINT32_MAX) != header.crc)) {
        return PRL_MGR_ERR_CRC;
    }
    return status;
}

PRL_MGR_STATUS_T prl_mgr_init_params(const char *path)
{
    /* Оба входа используют один флаг. Параллельная инициализация запрещена. */
    static bool published = false;
    if (published) {
        return PRL_MGR_ALREADY_LOADED;
    }
    if (path == NULL) {
        return PRL_MGR_ERR_FILE_OPEN;
    }

    int fd;
    do {
        fd = open(path, O_RDONLY);
    } while ((fd < 0) && (errno == EINTR));
    if (fd < 0) {
        return PRL_MGR_ERR_FILE_OPEN;
    }

    SHARED_T shared = {0};
    PRL_MGR_STATUS_T status = load_params(fd, &shared);
    if (close(fd) != 0) {
        status |= PRL_MGR_ERR_FILE_CLOSE;
    }

    /* При отказе set_envp() адрес не должен стать видимым потребителям. */
    if ((status == PRL_MGR_OK) && !set_envp(0, PRL_PARAMS_CTX_ENV_NAME, shared.ctx)) {
        status = PRL_MGR_ERR_ENV_SET;
    }
    if (status != PRL_MGR_OK) {
        return status | prl_mgr_free_shared(shared.addr);
    }

    published = true;
    return PRL_MGR_OK;
}

/* Для старого диспетчера сохраняем приоритет ошибки отката, затем загрузки.
 * Ошибка закрытия влияет на результат, только если загрузка удалась. */
PRL_MGR_LEGACY_STATUS_T prl_mgr_params_init(void)
{
    const PRL_MGR_STATUS_T status = prl_mgr_init_params(PRL_PARAMS_PATH);
    if (status == PRL_MGR_OK) {
        return PRL_MGR_LEGACY_OK;
    }
    if (status == PRL_MGR_ALREADY_LOADED) {
        return PRL_MGR_LEGACY_ALREADY_LOADED;
    }
    if ((status & PRL_MGR_ERR_MM_FREE) != 0U) {
        return PRL_MGR_ERR_FREE;
    }
    if ((status & PRL_MGR_ERR_ENV_SET) != 0U) {
        return PRL_MGR_ERR_ENV;
    }
    if ((status & PRL_MGR_ERR_MM_ALLOC) != 0U) {
        return PRL_MGR_ERR_MEMORY;
    }
    if ((status & (PRL_MGR_ERR_FORMAT | PRL_MGR_ERR_CRC)) != 0U) {
        return FMT_ERR;
    }
    return FILE_ERR;
}
