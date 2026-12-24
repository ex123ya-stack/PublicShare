#ifndef PRL_MANAGER_INTERNAL_H
#define PRL_MANAGER_INTERNAL_H

#include "params-lib-manager.h"

#include <stdbool.h>
#include <stddef.h>

bool prl_read_exact(int fd, void *dst, size_t size);

/* Вызывает только менеджер после проверки повторной инициализации. */
PRL_MGR_STATUS_T prl_mgr_init_params(void);

#endif
