#ifndef PRL_MGR_LOADERS_H
#define PRL_MGR_LOADERS_H

#include "params-lib-manager.h"

#include <stdbool.h>
#include <stddef.h>
bool prl_read_exact(int fd, void *dst, size_t size);

/* fd принадлежит менеджеру и стоит в начале неизменяемого файла.
 * При успехе в ENV уже лежит адрес региона. При ошибке ENV не меняется. */
PRL_MGR_STATUS_T prl_manager_load_params(int fd);

#endif
