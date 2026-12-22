#ifndef PARAMS_LIB_MANAGER_H
#define PARAMS_LIB_MANAGER_H

/* Отдельные коды загрузчика. Если в проекте уже есть общий тип ошибок,
 * сопоставить значения здесь, не меняя логику чтения. */
typedef enum {
    PRL_MGR_OK = 0,
    PRL_MGR_ALREADY_LOADED,      /* В этом экземпляре менеджера уже был успех. */
    PRL_MGR_LOADED_CLOSE_ERROR,  /* ENV опубликован, но close() сообщил ошибку. */
    PRL_MGR_ERR_OPEN,
    PRL_MGR_ERR_READ,
    PRL_MGR_ERR_TRUNCATED,
    PRL_MGR_ERR_IMAGE,           /* Сигнатура, размеры, смещения или выравнивание. */
    PRL_MGR_ERR_MEMORY,
    PRL_MGR_ERR_CRC,
    PRL_MGR_ERR_ENV,
    PRL_MGR_ERR_FREE             /* Откат не завершён, возможна утечка региона. */
} PRL_MGR_STATUS_T;

/* Вызывает один диспетчер до запуска потребителей. Восстановление из NVM
 * выполняется отдельно. После ERR_FREE проверить состояние памяти до повтора. */
PRL_MGR_STATUS_T prl_mgr_params_init(void);

#endif
