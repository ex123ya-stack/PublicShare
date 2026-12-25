/* Каждый тест запускается в своём процессе из run.py. Реальные open/read/fstat
 * работают с файлом, который независимо от C-кода сформировал Python. */
#include "params-lib-manager.h"
#include "params-lib-param-internal.h"
#include <ose.h>

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

static const char *scenario;
static const char *image_path;
static PRL_PARAMS_CONTEXT_T *published;
static void *allocation;
static size_t region_bytes;
static unsigned int alloc_calls;
static unsigned int free_calls;
static unsigned int env_calls;
static unsigned int open_calls;
static unsigned int stat_calls;
static unsigned int close_calls;
static unsigned int read_calls;
static size_t bytes_read;

static int is_case(const char *name)
{
    return strcmp(scenario, name) == 0;
}

/* GNU ld --wrap: ошибки системных вызовов до и после выделения региона. */
int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...)
{
    assert(flags == O_RDONLY);
    assert(strcmp(path, image_path) == 0);
    ++open_calls;
    if (is_case("open_intr") && (open_calls == 1U)) {
        errno = EINTR;
        return -1;
    }
    return __real_open(path, flags);
}

int __real_fstat(int fd, struct stat *info);
int __wrap_fstat(int fd, struct stat *info)
{
    ++stat_calls;
    if (is_case("stat_intr") && (stat_calls == 1U)) {
        errno = EINTR;
        return -1;
    }
    if (is_case("stat_error")) {
        errno = EIO;
        return -1;
    }
    return __real_fstat(fd, info);
}

ssize_t __real_read(int fd, void *buffer, size_t size);
ssize_t __wrap_read(int fd, void *buffer, size_t size)
{
    ++read_calls;
    if (is_case("short") || is_case("short_reverse")) {
        if ((read_calls == 1U) || (read_calls == 14U)) {
            errno = EINTR;
            return -1;
        }
        if (size > 3U) {
            size = 3U;
        }
    }
    if (((read_calls == 3U) && (is_case("io") || is_case("io_close") || is_case("io_close_free"))) ||
        (is_case("io_gap") && (bytes_read > 47U))) {
        errno = EIO;
        return -1;
    }
    if (is_case("desc_eof") && (read_calls == 2U)) {
        size = 5U;
    }
    if (((read_calls == 3U) && (is_case("eof") || is_case("desc_eof"))) ||
        (is_case("eof_tail") && (size == 3U))) {
        return 0;
    }
    const ssize_t n = __real_read(fd, buffer, size);
    if (n > 0) {
        bytes_read += (size_t)n;
    }
    return n;
}

int __real_close(int fd);
int __wrap_close(int fd)
{
    ++close_calls;
    int rc = __real_close(fd);
    if (is_case("io_close_free") || is_case("close") || is_case("io_close") || is_case("free_close") ||
        (is_case("retry_close") && close_calls == 1U)) {
        errno = EIO;
        rc = -1;
    }
    return rc;
}

OSADDRESS ose_mmap(const char *name, OSADDRESS addr, size_t size,
                   U32 access, U32 options, mm_status_t *status)
{
    ++alloc_calls;
    assert(allocation == NULL && addr == 0U);
    assert(strcmp(name, PRL_PARAMS_REGION) == 0);
    assert(access == PRL_PARAMS_ACCESS && options == PRL_PARAMS_OPTIONS);
    *status = is_case("nomem") ? 1 : 0;
    if (*status != 0 || is_case("zero_addr")) {
        return 0U;
    }

    assert(posix_memalign(&allocation, 4096U, size) == 0);
    region_bytes = size;
    memset(allocation, 0xA5, size);
    if (is_case("misaligned") || is_case("free_align")) {
        return (OSADDRESS)allocation + 1U;
    }
    return (OSADDRESS)allocation;
}

mm_status_t ose_mm_free(OSADDRESS addr)
{
    void *base = (void *)addr;
    assert(published == NULL);
    assert(allocation != NULL);
    if (is_case("misaligned") || is_case("free_align")) {
        assert(base == (unsigned char *)allocation + 1U);
    } else {
        assert(base == allocation);
    }
    ++free_calls;
    if (is_case("io_close_free") || is_case("free_align") ||
        is_case("free_env") || is_case("free_close")) {
        return 1;
    }
    free(allocation);
    allocation = NULL;
    return 0;
}

OSBOOLEAN set_envp(int pid, const char *name, void *value)
{
    assert(close_calls == alloc_calls);
    ++env_calls;
    struct stat file_info;
    assert(stat(image_path, &file_info) == 0);
    /* Ровно один проход на каждую попытку, даже при обратном порядке. */
    assert(bytes_read == (size_t)file_info.st_size * alloc_calls);
    assert(pid == 0);
    assert(strcmp(name, PRL_PARAMS_CTX_ENV_NAME) == 0);
    assert(value == allocation);
    assert(published == NULL);

    /* Проверяем содержимое именно в момент публикации. */
    const PRL_PARAMS_CONTEXT_T *ctx = value;
    const uint32_t count = is_case("many") ? UINT16_MAX : (is_case("one") ? 1U : 2U);
    assert(ctx->desc_count == count);
    assert((uintptr_t)ctx->descs % _Alignof(PRL_PARAM_DESC_T) == 0U);
    assert((uintptr_t)ctx->data % (is_case("align1") ? 1U : 64U) == 0U);
    assert((uintptr_t)ctx->descs >= (uintptr_t)ctx + sizeof(*ctx));
    assert((uintptr_t)ctx->data >= (uintptr_t)&ctx->descs[count]);
    if (count == 2U) {
        assert(ctx->descs[0].offset == 4U && ctx->descs[0].info.size == 4U);
        assert(ctx->descs[0].info.flags == 0x0180U);
        assert(ctx->descs[1].offset == 0U && ctx->descs[1].info.size == 2U);
        assert(ctx->descs[1].info.flags == 0x0001U);
        assert(ctx->descs[0].info.updated_at == 0U);
        assert(ctx->descs[1].info.updated_at == 0U);
    } else {
        /* Проверяем все записи после расширения, включая пересечение в начале. */
        for (uint32_t i = 0U; i < count; ++i) {
            assert(ctx->descs[i].offset == count - 1U - i);
            assert(ctx->descs[i].info.size == 1U);
            assert(ctx->descs[i].info.flags == i);
            assert(ctx->descs[i].info.updated_at == 0U);
        }
    }
    const size_t data_len = (count == 2U) ? (is_case("large") ? 40000U : 8U) : count;
    assert((uintptr_t)ctx->data + data_len == (uintptr_t)ctx + region_bytes);
    for (size_t i = 0U; i < data_len; ++i) {
        assert(ctx->data[i] == (uint8_t)(i % 251U));
    }
    if (is_case("env") || is_case("free_env") || (is_case("retry") && (env_calls == 1U))) {
        return 0;
    }
    published = value;
    return 1;
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    scenario = argv[1];
    const int legacy = strcmp(argv[2], "legacy") == 0;
    image_path = legacy ? "params.bin" : "alternate.bin";
    const PRL_MGR_STATUS_T rc = legacy ? (PRL_MGR_STATUS_T)prl_mgr_params_init()
                                       : prl_mgr_init_params(image_path);
    assert(close_calls == (is_case("missing") ? 0U : 1U));
    if (is_case("normal") || is_case("one") || is_case("many")) {
        /* При полном чтении нужны только заголовок и две секции. */
        assert(read_calls == 3U);
    }
    if (is_case("retry_close")) {
        assert(rc == (legacy ? FILE_ERR : PRL_MGR_ERR_FILE_CLOSE) && allocation == NULL && published == NULL);
        assert(env_calls == 0U && free_calls == 1U);
        assert(prl_mgr_init_params(image_path) == PRL_MGR_OK);
        assert(close_calls == 2U && alloc_calls == 2U && free_calls == 1U);
        assert(env_calls == 1U && published != NULL && published == allocation);
        free(allocation);
        return 0;
    }
    if (is_case("retry")) {
        /* Ошибка публикации оставляет менеджер в состоянии до загрузки. */
        assert(rc == (legacy ? PRL_MGR_ERR_ENV : PRL_MGR_ERR_ENV_SET) && allocation == NULL && published == NULL);
        assert(prl_mgr_init_params(image_path) == PRL_MGR_OK);
        assert(close_calls == 2U);
        assert(published != NULL && published == allocation);
        assert(alloc_calls == 2U && env_calls == 2U && free_calls == 1U);
        free(allocation);
        return 0;
    }
    if (is_case("missing") || is_case("stat_error")) {
        assert(read_calls == 0U && alloc_calls == 0U);
        const PRL_MGR_STATUS_T error = is_case("missing") ? PRL_MGR_ERR_FILE_OPEN
                                                         : PRL_MGR_ERR_FILE_STAT;
        assert(rc == (legacy ? FILE_ERR : error));
    } else if (is_case("header_eof")) {
        assert(rc == (legacy ? FILE_ERR : PRL_MGR_ERR_FILE_READ));
    } else if (strncmp(scenario, "bad_", 4U) == 0) {
        assert(rc == (legacy ? FMT_ERR : PRL_MGR_ERR_FORMAT) && alloc_calls == 0U);
    } else if (is_case("io_close_free") || is_case("free_align") ||
        is_case("free_env") || is_case("free_close")) {
        PRL_MGR_STATUS_T errors = PRL_MGR_ERR_MM_FREE;
        if (is_case("free_align")) {
            errors |= PRL_MGR_ERR_MM_ALLOC;
        } else if (is_case("free_env")) {
            errors |= PRL_MGR_ERR_ENV_SET;
        } else {
            errors |= PRL_MGR_ERR_FILE_CLOSE;
            if (is_case("io_close_free")) {
                errors |= PRL_MGR_ERR_FILE_READ;
            }
        }
        assert(rc == (legacy ? PRL_MGR_ERR_FREE : errors) && published == NULL);
        assert(alloc_calls == 1U && free_calls == 1U && allocation != NULL);
        assert(env_calls == (is_case("free_env") ? 1U : 0U));
        free(allocation); /* Убираем имитацию утечки после проверки. */
        return 0;
    } else if (is_case("zero_addr") || is_case("nomem") || is_case("misaligned")) {
        assert(rc == (legacy ? PRL_MGR_ERR_MEMORY : PRL_MGR_ERR_MM_ALLOC));
    } else if (is_case("io_close")) {
        assert(rc == (legacy ? FILE_ERR : (PRL_MGR_ERR_FILE_READ | PRL_MGR_ERR_FILE_CLOSE)));
    } else if (is_case("io") || is_case("io_gap")) {
        assert(rc == (legacy ? FILE_ERR : PRL_MGR_ERR_FILE_READ));
    } else if (is_case("eof") || is_case("desc_eof") || is_case("eof_tail")) {
        assert(rc == (legacy ? FILE_ERR : PRL_MGR_ERR_FILE_READ));
    } else if (is_case("close")) {
        assert(rc == (legacy ? FILE_ERR : PRL_MGR_ERR_FILE_CLOSE) && alloc_calls == 1U && free_calls == 1U);
    } else if (is_case("env")) {
        assert(rc == (legacy ? PRL_MGR_ERR_ENV : PRL_MGR_ERR_ENV_SET));
    } else if (is_case("slice")) {
        assert(rc == (legacy ? FMT_ERR : PRL_MGR_ERR_FORMAT) && alloc_calls == 1U);
    } else if (strncmp(scenario, "crc_", 4U) == 0) {
        assert(rc == (legacy ? FMT_ERR : PRL_MGR_ERR_CRC));
    } else {
        assert(rc == PRL_MGR_OK);
        assert(published != NULL && published == allocation);
        assert(prl_mgr_params_init() == PRL_MGR_ALREADY_LOADED);
        assert(prl_mgr_init_params(image_path) == PRL_MGR_ALREADY_LOADED);
        assert(close_calls == 1U);
        assert(alloc_calls == 1U && env_calls == 1U && free_calls == 0U);
        free(allocation); /* Конец тестового процесса, потребителей нет. */
        return 0;
    }

    /* Ошибка до публикации не оставляет ссылок или утечек памяти. */
    assert(allocation == NULL && published == NULL);
    assert(env_calls == (is_case("env") ? 1U : 0U));
    assert(free_calls == ((is_case("nomem") || is_case("zero_addr")) ? 0U : alloc_calls));
    return 0;
}
