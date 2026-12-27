#ifndef PRL_PARAMS_TYPES_H
#define PRL_PARAMS_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#include "../prl-types.macro.h"

/*
 * First pass: let params.def include headers declaring custom types.
 * The PRL_PARAM definition is empty because this pass only gathers includes.
 */
#define PRL_PARAMS_INCLUDE_TYPES
#define PRL_PARAM(key, type, flags, default_value)
#include "../prl-schema.def"
#undef PRL_PARAM
#undef PRL_PARAMS_INCLUDE_TYPES

/*
 * Second pass: generate one typedef per key.
 * The typedef names are internal implementation names exposed through
 * PRL_TYPE_OF(key).
 */
#define PRL_PARAM(key, type, flags, default_value) \
    typedef type PRL_TYPE_OF_##key;

#include "../prl-schema.def"
#undef PRL_PARAM

#endif /* PRL_PARAMS_TYPES_H */
