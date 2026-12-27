#ifndef PARAMS_LIB_PARAM_INTERNAL_H
#define PARAMS_LIB_PARAM_INTERNAL_H
#include "params-lib-param-types.h"
#include <stdint.h>
#define PRL_PARAMS_CTX_ENV_NAME "PRL_PARAMS_CONTEXT"
typedef struct {
    uint32_t offset;
    PRL_PARAM_INFO_T info;
} PRL_PARAM_DESC_T;
typedef struct {
    uint8_t *data;
    PRL_PARAM_DESC_T *descs;
    uint32_t desc_count;
} PRL_PARAMS_CONTEXT_T;
#endif
