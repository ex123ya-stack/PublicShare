#ifndef PRL_PARAMS_ACCESS_H
#define PRL_PARAMS_ACCESS_H

#include "prl-params-ids.h"
#include "prl-params-types.h"
#include "params-lib-param.h"

/* Проверка типа указателя до преобразования к байтовому буферу. */
#define PRL_PARAM_GET(key, value) \
    prl_param_get(PRL_PARAM_ID(key), \
        (uint8_t *)_Generic((value), PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)))

#define PRL_PARAM_SET(key, value) \
    prl_param_set(PRL_PARAM_ID(key), \
        (const uint8_t *)_Generic((value), \
            PRL_TYPE_OF(key) *: (value), \
            const PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)))

#define PRL_PARAM_GET_EX(key, value, info) \
    prl_param_get_ex(PRL_PARAM_ID(key), \
        (uint8_t *)_Generic((value), PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)), (info))

#define PRL_PARAM_SET_EX(key, value, mask, flags) \
    prl_param_set_ex(PRL_PARAM_ID(key), \
        (const uint8_t *)_Generic((value), \
            PRL_TYPE_OF(key) *: (value), \
            const PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)), (mask), (flags))

#define PRL_PARAM_READ(key, value, size) \
    prl_param_read(PRL_PARAM_ID(key), \
        (uint8_t *)_Generic((value), PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)), (size))

#define PRL_PARAM_READ_WITH_INFO(key, value, info) \
    prl_param_read_with_info(PRL_PARAM_ID(key), \
        (uint8_t *)_Generic((value), PRL_TYPE_OF(key) *: (value)), \
        sizeof(PRL_TYPE_OF(key)), (info))

#define PRL_PARAM_GET_INFO(key, info) \
    prl_param_get_info(PRL_PARAM_ID(key), (info))

#define PRL_PARAM_GET_SIZE(key, size) \
    prl_param_get_size(PRL_PARAM_ID(key), (size))

#define PRL_PARAM_GET_UPDATED_AT(key, updated_at) \
    prl_param_get_updated_at(PRL_PARAM_ID(key), (updated_at))

#define PRL_PARAM_GET_FLAGS(key, flags) \
    prl_param_get_flags(PRL_PARAM_ID(key), (flags))

#define PRL_PARAM_SET_FLAGS(key, mask, value) \
    prl_param_set_flags(PRL_PARAM_ID(key), (mask), (value))

#define PRL_PARAM_ENABLE_FLAGS(key, flags) \
    prl_param_enable_flags(PRL_PARAM_ID(key), (flags))

#define PRL_PARAM_DISABLE_FLAGS(key, flags) \
    prl_param_disable_flags(PRL_PARAM_ID(key), (flags))

#endif
