#include "params-lib-manager.h"
#include "params-lib-manager-internal.h"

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
        return PRL_MGR_ERR_OPEN;
    }

    PRL_MGR_STATUS_T status = prl_mgr_load_params_bin(fd);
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
