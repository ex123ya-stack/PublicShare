#ifndef PRL_PARAMS_TYPES_H
#define PRL_PARAMS_TYPES_H
#include <stdint.h>
#include "../prl-types.macro.h"

/* Pass 1: include the custom type declarations requested by this subsystem. */
#define PRL_PARAMS_INCLUDE_TYPES
#define PRL_PARAM(key, type, flags, default_value)
#include "../prl-schema.def"
#undef PRL_PARAM
#undef PRL_PARAMS_INCLUDE_TYPES

/* Pass 2: generate the key-specific typedefs. */
#define PRL_PARAM(key, type, flags, default_value) typedef type PRL_TYPE_OF_##key;
#include "../prl-schema.def"
#undef PRL_PARAM
#endif
