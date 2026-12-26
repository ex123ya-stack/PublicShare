#include "params-lib-manager-internal.h"
#include "params-lib-param-image.h"
#include "params-lib-param-internal.h"

#include <string.h>

_Static_assert(SIZE_MAX >= UINT32_MAX, "Need 32-bit size_t");
_Static_assert(sizeof(PRL_PARAM_DESC_T) >= sizeof(PRL_PARAM_IMAGE_DESC_T),
               "Descriptor ABI");

static PRL_MGR_STATUS_T read_header(PRL_MGR_LOAD_STATE_T *state,
                                    PRL_PARAMS_IMAGE_HEADER *header)
{
    PRL_MGR_STATUS_T status = prl_mgr_read_raw(state, header, sizeof(*header));
    if (status != PRL_MGR_OK) {
        return status;
    }
    prl_mgr_update_crc(state, header, offsetof(PRL_PARAMS_IMAGE_HEADER, crc));
    return PRL_MGR_OK;
}

static bool validate_header(const PRL_PARAMS_IMAGE_HEADER *h, size_t file_size)
{
    const size_t end = file_size;
    if (h->magic != PRL_PARAMS_SIGNATURE || !h->desc_count || !h->data_size ||
        !h->data_align ||
        (h->data_align & (h->data_align - 1U)) != 0U) {
        return false;
    }
    if (h->desc_offset < sizeof(*h) || h->desc_offset > end ||
        h->data_offset < sizeof(*h) || h->data_offset > end) {
        return false;
    }

    /* Первая секция заканчивается до начала второй, вторая до конца файла. */
    const bool first = h->desc_offset < h->data_offset;
    const size_t desc_limit = first ? h->data_offset : end;
    const size_t data_limit = first ? end : h->desc_offset;
    return h->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T) <= desc_limit - h->desc_offset &&
           h->data_size <= data_limit - h->data_offset;
}


static PRL_MGR_STATUS_T free_context(PRL_PARAMS_CONTEXT_T *ctx)
{
    return prl_mgr_free_shared(ctx == NULL ? 0UL : (OSADDRESS)ctx);
}

static PRL_MGR_STATUS_T alloc_context(const PRL_PARAMS_IMAGE_HEADER *h,
                                     PRL_PARAMS_CONTEXT_T **out)
{
    const size_t descs_offset = prl_mgr_align_up(
        sizeof(PRL_PARAMS_CONTEXT_T), _Alignof(PRL_PARAM_DESC_T));
    if (h->desc_count > (SIZE_MAX - descs_offset) / sizeof(PRL_PARAM_DESC_T)) {
        return PRL_MGR_ERR_FORMAT;
    }
    const size_t descs_end = descs_offset + h->desc_count * sizeof(PRL_PARAM_DESC_T);
    const size_t mask = h->data_align - 1U;
    if (mask > SIZE_MAX - descs_end ||
        h->data_size > SIZE_MAX - descs_end - mask) {
        return PRL_MGR_ERR_FORMAT;
    }
    const size_t total_size = descs_end + mask + h->data_size;
    OSADDRESS addr;
    PRL_MGR_STATUS_T status = prl_mgr_alloc_shared(total_size, &addr);
    if (status != PRL_MGR_OK) {
        return status;
    }
    if (addr % _Alignof(PRL_PARAMS_CONTEXT_T) != 0U ||
        addr % _Alignof(PRL_PARAM_DESC_T) != 0U ||
        total_size - 1U > (OSADDRESS)-1 - addr) {
        return PRL_MGR_ERR_MM_ALLOC | prl_mgr_free_shared(addr);
    }
    const OSADDRESS data_addr = addr + descs_end;
    const size_t padding = (size_t)((0UL - data_addr) & mask);
    PRL_PARAMS_CONTEXT_T *ctx = (PRL_PARAMS_CONTEXT_T *)addr;
    ctx->descs = (PRL_PARAM_DESC_T *)(addr + descs_offset);
    ctx->data = (uint8_t *)(data_addr + padding);
    ctx->desc_count = h->desc_count;
    *out = ctx;
    return PRL_MGR_OK;
}

static PRL_MGR_STATUS_T load_descs(PRL_MGR_LOAD_STATE_T *state,
                                  PRL_PARAMS_CONTEXT_T *ctx, size_t data_size)
{
    unsigned char *raw = (unsigned char *)ctx->descs;
    PRL_MGR_STATUS_T status = prl_mgr_read(
        state, raw, ctx->desc_count * sizeof(PRL_PARAM_IMAGE_DESC_T));
    if (status != PRL_MGR_OK) {
        return status;
    }
    /* Расширяем с конца, чтобы сохранить ещё не прочитанные записи. */
    for (uint32_t i = ctx->desc_count; i != 0U; --i) {
        const uint32_t id = i - 1U;
        PRL_PARAM_IMAGE_DESC_T src;
        memcpy(&src, raw + id * sizeof(src), sizeof(src));
        if (src.offset > data_size || src.size > data_size - src.offset) {
            return PRL_MGR_ERR_FORMAT;
        }
        ctx->descs[id] = (PRL_PARAM_DESC_T){
            .offset = src.offset,
            .info = {.size = src.size, .flags = src.flags, .updated_at = 0U}
        };
    }
    return PRL_MGR_OK;
}


static PRL_MGR_STATUS_T load_sections(PRL_MGR_LOAD_STATE_T *state,
                                     const PRL_PARAMS_IMAGE_HEADER *h,
                                     PRL_PARAMS_CONTEXT_T *ctx)
{
    PRL_MGR_STATUS_T status;
    if (h->desc_offset < h->data_offset) {
        status = prl_mgr_skip(state, h->desc_offset - state->pos);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = load_descs(state, ctx, h->data_size);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = prl_mgr_skip(state, h->data_offset - state->pos);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = prl_mgr_read(state, ctx->data, h->data_size);
        if (status != PRL_MGR_OK) {
            return status;
        }
    } else {
        status = prl_mgr_skip(state, h->data_offset - state->pos);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = prl_mgr_read(state, ctx->data, h->data_size);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = prl_mgr_skip(state, h->desc_offset - state->pos);
        if (status != PRL_MGR_OK) {
            return status;
        }
        status = load_descs(state, ctx, h->data_size);
        if (status != PRL_MGR_OK) {
            return status;
        }
    }
    return prl_mgr_skip(state, state->file_size - state->pos);
}

/* Caller owns the allocated context, including on subsequent load failure. */
static PRL_MGR_STATUS_T load_params(PRL_MGR_LOAD_STATE_T *state,
                                   PRL_PARAMS_CONTEXT_T **ctx)
{
    PRL_PARAMS_IMAGE_HEADER header;
    if (state->file_size < sizeof(header)) {
        return PRL_MGR_ERR_FORMAT;
    }
    PRL_MGR_STATUS_T status = read_header(state, &header);
    if (status != PRL_MGR_OK) {
        return status;
    }
    if (!validate_header(&header, state->file_size)) {
        return PRL_MGR_ERR_FORMAT;
    }
    status = alloc_context(&header, ctx);
    if (status != PRL_MGR_OK) {
        return status;
    }
    status = load_sections(state, &header, *ctx);
    if (status != PRL_MGR_OK) {
        return status;
    }
    if ((state->crc ^ UINT32_MAX) != header.crc) {
        return PRL_MGR_ERR_CRC;
    }
    return PRL_MGR_OK;
}

PRL_MGR_STATUS_T prl_mgr_init_params(const char *path)
{
    static bool published = false;
    if (published) {
        return PRL_MGR_ALREADY_LOADED;
    }
    PRL_MGR_LOAD_STATE_T state;
    PRL_MGR_STATUS_T status = prl_mgr_open(&state, path);
    if (status != PRL_MGR_OK) {
        return status;
    }
    PRL_PARAMS_CONTEXT_T *ctx = NULL;
    status = load_params(&state, &ctx);
    status |= prl_mgr_close(&state);
    if (status == PRL_MGR_OK && !set_envp(0, PRL_PARAMS_CTX_ENV_NAME, ctx)) {
        status = PRL_MGR_ERR_ENV_SET;
    }
    if (status != PRL_MGR_OK) {
        return status | free_context(ctx);
    }
    published = true;
    return PRL_MGR_OK;
}
