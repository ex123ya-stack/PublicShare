#ifndef PRL_PARAMS_ACCESS_H
#define PRL_PARAMS_ACCESS_H

#include "params-types.h"
#include "params-ids.h"

/*
 * Include the public low-level params-lib declarations.
 * Adjust this include if the actual installed header has another name.
 */
#include <params-lib.h>

/*
 * Strict pointer-type selection.
 * GET expects a writable output pointer.
 * SET accepts both mutable and const input pointers because the low-level
 * setter is expected to take const void *.
 */
#define PRL_PARAM_GET(key, value)                                      \
    _Generic((value),                                                  \
        PRL_TYPE_OF(key) *: prl_param_get                              \
    )(PRL_PARAM_ID(key), (value))

#define PRL_PARAM_SET(key, value)                                      \
    _Generic((value),                                                  \
        PRL_TYPE_OF(key) *: prl_param_set,                             \
        const PRL_TYPE_OF(key) *: prl_param_set                        \
    )(PRL_PARAM_ID(key), (value))

/*
 * Assumed low-level signature:
 *   prl_param_get_flags(id, flags_out)
 *
 * Confirm the actual params-lib function name and argument order.
 */
#define PRL_PARAM_GET_FLAGS(key, flags) \
    prl_param_get_flags(PRL_PARAM_ID(key), (flags))

#endif /* PRL_PARAMS_ACCESS_H */
