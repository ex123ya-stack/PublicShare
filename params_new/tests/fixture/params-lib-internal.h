#ifndef TEST_PARAMS_LIB_INTERNAL_H
#define TEST_PARAMS_LIB_INTERNAL_H

#include "params-lib-param-image.h"

#define PRL_PARAMS_CTX_ENV_NAME "PRL_PARAMS_CONTEXT"

typedef struct {
    PRL_PARAM_SIZE_T size;
    PRL_PARAM_FLAGS_T flags;
    PRL_PARAM_TIME_T updated_at;
} PRL_PARAM_INFO_T;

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
