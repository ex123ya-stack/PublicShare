#include "params-lib-manager.h"
#include "params-lib-manager-internal.h"

#include <limits.h>
#include <errno.h>
#include <stdbool.h>
#include <unistd.h>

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

/* Короткое чтение допустимо. Ноль до конца запроса означает обрыв файла. */
bool prl_mgr_read_exact(int fd, unsigned char *out, size_t size)
{
    while (size != 0U) {
        const size_t count = (size > (size_t)SSIZE_MAX) ? (size_t)SSIZE_MAX : size;
        const ssize_t n = read(fd, out, count);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (n == 0) {
            return false;
        }
        out += (size_t)n;
        size -= (size_t)n;
    }
    return true;
}
