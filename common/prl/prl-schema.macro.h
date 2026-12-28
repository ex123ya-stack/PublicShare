/*
 * X-macro schema processing. Intentionally has no include guard.
 * Undefined entry macros are ignored. All entry macros are undefined
 * after each pass. PRL_*_INCLUDE_* switches remain caller-owned.
 */
#ifndef PRL_PARAM
#define PRL_PARAM(key, type, flags, default_value)
#endif

#ifndef PRL_ARRAY
#define PRL_ARRAY(key, type, count, flags, default_value)
#endif

#ifndef PRL_CONST
#define PRL_CONST(key, type, flags, value)
#endif

#include "prl-schema.def"

#undef PRL_PARAM
#undef PRL_ARRAY
#undef PRL_CONST
