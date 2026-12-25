#ifndef PARAMS_LIB_MANAGER_H
#define PARAMS_LIB_MANAGER_H

#include <stdint.h>

/* Новый API возвращает маску. Ошибки закрытия и отката могут сопровождать
 * первичную ошибку. Инициализацию выполняет один диспетчер до старта клиентов. */
typedef uint32_t PRL_MGR_STATUS_T;

#define PRL_MGR_OK              UINT32_C(0)
#define PRL_MGR_ALREADY_LOADED  (UINT32_C(1) << 0)
#define PRL_MGR_ERR_FILE_OPEN   (UINT32_C(1) << 1)
#define PRL_MGR_ERR_FILE_STAT   (UINT32_C(1) << 2)
#define PRL_MGR_ERR_FILE_READ   (UINT32_C(1) << 3)
#define PRL_MGR_ERR_FILE_CLOSE  (UINT32_C(1) << 4)
#define PRL_MGR_ERR_FORMAT      (UINT32_C(1) << 5)
#define PRL_MGR_ERR_CRC         (UINT32_C(1) << 6)
#define PRL_MGR_ERR_MM_ALLOC    (UINT32_C(1) << 7)
#define PRL_MGR_ERR_MM_FREE     (UINT32_C(1) << 8)
#define PRL_MGR_ERR_ENV_SET     (UINT32_C(1) << 9)

/* Путь выбирает диспетчер. После ERR_MM_FREE проверить регион до повтора. */
PRL_MGR_STATUS_T prl_mgr_init_params(const char *path);

/* Прежний вход с путём PRL_PARAMS_PATH и одиночными кодами 0..7.
 * Только для совместимости. Эти коды нельзя объединять как маски. */
typedef enum {
    PRL_MGR_LEGACY_OK = 0,
    PRL_MGR_LEGACY_ALREADY_LOADED = 1,
    PRL_MGR_LOADED_CLOSE_ERROR = 2,
    FILE_ERR = 3,
    FMT_ERR = 4,
    PRL_MGR_ERR_MEMORY = 5,
    PRL_MGR_ERR_ENV = 6,
    PRL_MGR_ERR_FREE = 7
} PRL_MGR_LEGACY_STATUS_T;

PRL_MGR_LEGACY_STATUS_T prl_mgr_params_init(void);

#endif
