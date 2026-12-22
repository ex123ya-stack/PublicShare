#include "params-lib-manager.h"
#include "params-lib-manager-internal.h"

#include <limits.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <unistd.h>

/* Путь можно задать при сборке, например -DPRL_PARAMS_PATH='"/bin/params.bin"'. */
#ifndef PRL_PARAMS_PATH
#define PRL_PARAMS_PATH "params.bin"
#endif

PRL_MGR_STATUS_T prl_mgr_params_init(void)
{
    /* Флаг защищает от повторного вызова одним диспетчером. Конкурентный
     * запуск нескольких инициализаторов в этот контракт не входит. */
    static bool published = false;
    if (published) {
        return PRL_MGR_ALREADY_LOADED;
    }

    int fd;
    do {
        fd = open(PRL_PARAMS_PATH, O_RDONLY);
    } while ((fd < 0) && (errno == EINTR));
    if (fd < 0) {
        return FILE_ERR;
    }

    PRL_MGR_STATUS_T status = prl_manager_load_params(fd);
    /* Закрываем один раз. При ошибке загрузки сохраняем её код. */
    const int close_status = close(fd);

    if (status == PRL_MGR_OK) {
        published = true;

        /* Контекст уже виден модулям. Его нельзя освободить или загрузить
         * второй раз из-за ошибки закрытия входного файла. */
        if (close_status != 0) {
            status = PRL_MGR_LOADED_CLOSE_ERROR;
        }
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

