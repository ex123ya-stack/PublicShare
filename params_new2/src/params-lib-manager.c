#include "params-lib-manager.h"
#include "params-lib-manager-internal.h"

#include <limits.h>
#include <errno.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ose_spi/checksum.h>

/* Единственная точка настройки общей памяти OSE для загрузчиков. */
PRL_MGR_STATUS_T prl_mgr_alloc_shared(size_t size, OSADDRESS *addr)
{
    mm_status_t status = 0;
    const OSADDRESS region = ose_mmap(PRL_PARAMS_REGION, 0UL, size,
                                      PRL_PARAMS_ACCESS, PRL_PARAMS_OPTIONS, &status);
    if ((status != 0) || (region == 0UL)) {
        return PRL_MGR_ERR_MM_ALLOC;
    }

    *addr = region;
    return PRL_MGR_OK;
}

PRL_MGR_STATUS_T prl_mgr_free_shared(OSADDRESS addr)
{
    if ((addr != 0UL) && (ose_mm_free(addr) != 0)) {
        return PRL_MGR_ERR_MM_FREE;
    }
    return PRL_MGR_OK;
}

PRL_MGR_STATUS_T prl_mgr_open(PRL_MGR_LOAD_STATE_T *state, const char *path)
{
    *state = (PRL_MGR_LOAD_STATE_T){.fd = -1, .crc = CRC32_INIT};
    if (path == NULL) {
        return PRL_MGR_ERR_FILE_OPEN;
    }

    do {
        state->fd = open(path, O_RDONLY);
    } while (state->fd < 0 && errno == EINTR);
    if (state->fd < 0) {
        return PRL_MGR_ERR_FILE_OPEN;
    }

    struct stat st;
    int rc;
    do {
        rc = fstat(state->fd, &st);
    } while (rc < 0 && errno == EINTR);
    if (rc != 0 || !S_ISREG(st.st_mode)) {
        return PRL_MGR_ERR_FILE_STAT | prl_mgr_close(state);
    }
    if (st.st_size < 0 || (uintmax_t)st.st_size > SIZE_MAX) {
        return PRL_MGR_ERR_FORMAT | prl_mgr_close(state);
    }
    state->file_size = (size_t)st.st_size;
    return PRL_MGR_OK;
}

PRL_MGR_STATUS_T prl_mgr_close(PRL_MGR_LOAD_STATE_T *state)
{
    const int fd = state->fd;
    state->fd = -1;
    return close(fd) == 0 ? PRL_MGR_OK : PRL_MGR_ERR_FILE_CLOSE;
}

bool prl_mgr_read_raw(PRL_MGR_LOAD_STATE_T *state, void *dst, size_t size)
{
    if (state->pos > state->file_size ||
        size > state->file_size - state->pos ||
        (size != 0U && dst == NULL)) {
        return false;
    }
    unsigned char *out = dst;
    while (size != 0U) {
        const size_t count = size > (size_t)SSIZE_MAX ? (size_t)SSIZE_MAX : size;
        const ssize_t n = read(state->fd, out, count);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return false;
        }
        state->pos += (size_t)n;
        out += (size_t)n;
        size -= (size_t)n;
    }
    return true;
}

bool prl_mgr_read(PRL_MGR_LOAD_STATE_T *state, void *dst, size_t size)
{
    if (state->pos > state->file_size ||
        size > state->file_size - state->pos ||
        (size != 0U && dst == NULL)) {
        return false;
    }
    unsigned char *out = dst;
    while (size != 0U) {
        const size_t n = size > (size_t)INT_MAX ? (size_t)INT_MAX : size;
        if (!prl_mgr_read_raw(state, out, n)) {
            return false;
        }
        state->crc = ose_crc32(state->crc, out, (int)n);
        out += n;
        size -= n;
    }
    return true;
}

bool prl_mgr_skip(PRL_MGR_LOAD_STATE_T *state, size_t size)
{
    if (state->pos > state->file_size ||
        size > state->file_size - state->pos) {
        return false;
    }
    unsigned char buf[128];
    while (size != 0U) {
        const size_t n = size < sizeof(buf) ? size : sizeof(buf);
        if (!prl_mgr_read(state, buf, n)) {
            return false;
        }
        size -= n;
    }
    return true;
}
