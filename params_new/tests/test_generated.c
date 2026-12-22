#include "params-lib-manager.h"
#include "params-lib-internal.h"
#include "prl-generated.h"
#include <ose.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static void *region;
OSADDRESS ose_mmap(const char *name, OSADDRESS addr, size_t size,
                   U32 access, U32 options, mm_status_t *status)
{
    (void)name; (void)addr; (void)access; (void)options;
    *status = posix_memalign(&region, 4096, size);
    return (OSADDRESS)region;
}

mm_status_t ose_mm_free(OSADDRESS addr)
{
    free((void *)addr);
    return 0;
}

OSBOOLEAN set_envp(int pid, const char *name, void *ptr)
{
    assert(pid == 0 && !strcmp(name, PRL_PARAMS_CTX_ENV_NAME));
    PRL_PARAMS_CONTEXT_T *ctx = ptr;
    assert(ctx->desc_count == 2 && PRL_PARAM_COUNT == 2);
    assert(PRL_ARRAY_COUNT == 1 && PRL_CONST_COUNT == 1);
    PRL_TYPE_OF(NAV_CONFIG) config;
    PRL_PARAM_DESC_T d = ctx->descs[PRL_PARAM_ID(NAV_CONFIG)];
    assert(d.info.size == sizeof(config) && d.info.flags == CRITICAL);
    memcpy(&config, ctx->data + d.offset, sizeof(config));
    assert(config.timeout == 1500 && config.limits[0] == -10 && config.limits[1] == 20);
    float gain;
    memcpy(&gain, ctx->data + ctx->descs[PRL_PARAM_ID(GAIN)].offset, sizeof(gain));
    assert(gain == 0.5f);
    return 1;
}

int main(void)
{
    assert(prl_mgr_params_init() == PRL_MGR_OK);
    free(region);
    return 0;
}
