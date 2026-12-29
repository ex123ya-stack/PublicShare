#include "prl-params-ids.h"
#include "prl-params-types.h"

#define PRL_PARAMS_INCLUDE_DEPS
#include "prl-schema.def"
#undef PRL_PARAMS_INCLUDE_DEPS

/* Повторное включение схемы не оставляет entry-макросов. */
#if defined(PRL_PARAM) || defined(PRL_ARRAY) || defined(PRL_CONST)
#error "Entry macros leaked"
#endif

_Static_assert(PRL_PARAMS_COUNT == 2, "Incorrect parameter count");
_Static_assert(PRL_PARAM_ID(EXAMPLE_CONFIG) == 0, "Incorrect first ID");
_Static_assert(PRL_PARAM_ID(EXAMPLE_TIMEOUT) == 1, "Incorrect second ID");
_Static_assert(_Generic((PRL_TYPE_OF(EXAMPLE_TIMEOUT))0, uint32_t: 1, default: 0),
               "Incorrect parameter type");

int main(void)
{
    PRL_TYPE_OF(EXAMPLE_CONFIG) config = EXAMPLE_CONFIG_DEFAULT;
    return config.first != 1U || config.second != 2U;
}
