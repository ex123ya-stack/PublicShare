#ifndef PRL_PARAMS_IDS_H
#define PRL_PARAMS_IDS_H

/*
 * IDs are local to the parameter subsystem. Do not reuse this enum for
 * arrays or constants.
 */
enum {
#define PRL_PARAM(key, type, flags, default_value) \
    PRL_PARAMS_ID_OF_##key,

#include "../prl-schema.def"
#undef PRL_PARAM

    PRL_PARAMS_COUNT
};

#define PRL_PARAM_ID(key) PRL_PARAMS_ID_OF_##key

#endif /* PRL_PARAMS_IDS_H */
