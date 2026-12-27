#ifndef PARAMS_LIB_PARAM_TYPES_H
#define PARAMS_LIB_PARAM_TYPES_H
#include <stdint.h>
typedef uint16_t PRL_PARAM_ID_T;
typedef uint16_t PRL_PARAM_SIZE_T;
typedef uint16_t PRL_PARAM_FLAGS_T;
typedef uint32_t PRL_PARAM_TIME_T;
typedef struct {
    PRL_PARAM_SIZE_T size;
    PRL_PARAM_FLAGS_T flags;
    PRL_PARAM_TIME_T updated_at;
} PRL_PARAM_INFO_T;
#endif
