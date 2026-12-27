#ifndef PRL_PARAMS_ACCESS_H
#define PRL_PARAMS_ACCESS_H
#include "params-types.h"
#include "params-ids.h"

/* Verify this installed public header name against the actual client API. */
#include <params-lib.h>

/* GET writes output, so only a mutable pointer is accepted. */
#define PRL_PARAM_GET(key, value) \
    _Generic((value), PRL_TYPE_OF(key) *: prl_param_get)(PRL_PARAM_ID(key), (value))

/* SET accepts mutable and const inputs; low-level setter must take const void *. */
#define PRL_PARAM_SET(key, value) \
    _Generic((value), \
        PRL_TYPE_OF(key) *: prl_param_set, \
        const PRL_TYPE_OF(key) *: prl_param_set \
    )(PRL_PARAM_ID(key), (value))

/* Assumed signature: prl_param_get_flags(id, flags_out). */
#define PRL_PARAM_GET_FLAGS(key, flags) prl_param_get_flags(PRL_PARAM_ID(key), (flags))
#endif
