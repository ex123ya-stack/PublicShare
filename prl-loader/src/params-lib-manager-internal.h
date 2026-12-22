#ifndef PRL_MGR_LOADERS_H
#define PRL_MGR_LOADERS_H

#include "params-lib-manager.h"
#include "crc-reader.h"

/* reader принадлежит менеджеру, находится в начале неизменяемого файла.
 * При успехе в ENV уже лежит адрес региона. При ошибке ENV не меняется. */
PRL_MGR_STATUS_T prl_mgr_load_params_bin(CRC_READER_T *reader);

#endif
