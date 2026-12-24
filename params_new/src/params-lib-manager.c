#include "params-lib-manager.h"
#include "params-lib-manager-internal.h"

#include <limits.h>
#include <errno.h>
#include <stdbool.h>
#include <unistd.h>

PRL_MGR_STATUS_T prl_mgr_params_init(void)
{
    /* Флаг защищает от повторного вызова одним диспетчером. Конкурентный
     * запуск нескольких инициализаторов в этот контракт не входит. */
    static bool published = false;
    if (published) {
        return PRL_MGR_ALREADY_LOADED;
    }

    const PRL_MGR_STATUS_T status = prl_mgr_init_params();
    if (status == PRL_MGR_OK) {
        published = true;
    }
    return status;
}

/* Короткое чтение допустимо. Ноль до конца запроса означает обрыв файла. */
bool prl_read_exact(int fd, void *dst, size_t size)
{
    unsigned char *out = dst;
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

