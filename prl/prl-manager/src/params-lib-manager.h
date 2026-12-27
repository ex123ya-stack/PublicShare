#ifndef PARAMS_LIB_MANAGER_H
#define PARAMS_LIB_MANAGER_H
#include <stdint.h>
typedef uint32_t PRL_MGR_STATUS_T;
enum {
    PRL_MGR_SUCCESS        = 0U,
    PRL_MGR_FMT_ERR        = 1U << 0,
    PRL_MGR_CORRUPTED_ERR  = 1U << 1,
    PRL_MGR_ALREADY_INIT   = 1U << 2,
    PRL_MGR_NULL_ARG       = 1U << 3,
    PRL_MGR_ERR_FILE_OPEN  = 1U << 4,
    PRL_MGR_ERR_FILE_CLOSE = 1U << 5,
    PRL_MGR_ERR_FILE_READ  = 1U << 6,
    PRL_MGR_ERR_FILE_SEEK  = 1U << 7,
    PRL_MGR_ERR_FILE_STAT  = 1U << 8,
    PRL_MGR_ERR_FILE_SIZE  = 1U << 9,
    PRL_MGR_ERR_MM_ALLOC   = 1U << 10,
    PRL_MGR_ERR_MM_FREE    = 1U << 11,
    PRL_MGR_ERR_ENV_SET    = 1U << 12
};
PRL_MGR_STATUS_T prl_mgr_init_params(const char *path);
/* Future subsystems; not implemented yet. */
/* PRL_MGR_STATUS_T prl_mgr_init_arrays(const char *path); */
/* PRL_MGR_STATUS_T prl_mgr_init_consts(const char *path); */
#endif
