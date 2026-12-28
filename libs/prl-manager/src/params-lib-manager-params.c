#include "params-lib-manager.h"
#include "params-lib-param-image.h"
#include "params-lib-param-internal.h"
#include "params-lib-manager-utils.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <ose.h>

#ifndef REGION_ALIGN
#define REGION_ALIGN PRL_MGR_ALLOC_ALIGN
#endif
/* CRC32_INIT is supplied by the existing project/image implementation. */

_Static_assert(PRL_MGR_ALLOC_ALIGN > 0U &&
               (PRL_MGR_ALLOC_ALIGN & (PRL_MGR_ALLOC_ALIGN - 1U)) == 0U,
               "Invalid allocation alignment");
_Static_assert(REGION_ALIGN <= PRL_MGR_ALLOC_ALIGN,
               "Data alignment exceeds allocation alignment");
_Static_assert(PRL_MGR_ALLOC_ALIGN % _Alignof(PRL_PARAMS_CONTEXT_T) == 0U,
               "Invalid context alignment");
_Static_assert(PRL_MGR_ALLOC_ALIGN % _Alignof(PRL_PARAM_DESC_T) == 0U,
               "Invalid descriptor alignment");
_Static_assert(offsetof(PRL_PARAMS_IMAGE_HEADER, crc) + sizeof(uint32_t) ==
               sizeof(PRL_PARAMS_IMAGE_HEADER),
               "Invalid image header layout");

static PRL_MGR_STATUS_T load_data(int fd, const PRL_PARAMS_IMAGE_HEADER *h,
                                  PRL_PARAMS_CONTEXT_T *ctx)
{
    PRL_MGR_STATUS_T s = prl_mgr_utils_seek(fd, (off_t)h->data_offset, SEEK_SET);
    if (s != PRL_MGR_SUCCESS) return s;
    return prl_mgr_utils_read_exact(fd, ctx->data, h->data_size);
}

static PRL_MGR_STATUS_T load_descs(int fd, const PRL_PARAMS_IMAGE_HEADER *h,
                                   PRL_PARAMS_CONTEXT_T *ctx)
{
    PRL_MGR_STATUS_T s = prl_mgr_utils_seek(fd, (off_t)h->desc_offset, SEEK_SET);
    if (s != PRL_MGR_SUCCESS) return s;

    for (size_t i = 0; i < h->desc_count; ++i) {
        PRL_PARAM_IMAGE_DESC_T d;
        s = prl_mgr_utils_read_exact(fd, &d, sizeof(d));
        if (s != PRL_MGR_SUCCESS) return s;

        /* FIX: subtraction check avoids overflow in offset + size. */
        if (d.size == 0U || d.offset > h->data_size ||
            d.size > h->data_size - d.offset) return PRL_MGR_FMT_ERR;

        /* FIX: metadata fields belong to the nested info member. */
        ctx->descs[i] = (PRL_PARAM_DESC_T) {
            .offset = d.offset,
            .info = { .size = d.size, .flags = d.flags, .updated_at = 0U }
        };
    }
    return PRL_MGR_SUCCESS;
}

static PRL_MGR_STATUS_T free_context(PRL_PARAMS_CONTEXT_T *ctx, size_t size)
{
    return prl_mgr_utils_free_shared((OSADDRESS)(uintptr_t)ctx, size);
}

static PRL_MGR_STATUS_T alloc_context(const PRL_PARAMS_IMAGE_HEADER *h,
                                      PRL_PARAMS_CONTEXT_T **out, size_t *shared_size)
{
    size_t descs_offset = prl_mgr_utils_align_up(
        sizeof(PRL_PARAMS_CONTEXT_T), _Alignof(PRL_PARAM_DESC_T));
    if (h->desc_count > (SIZE_MAX - descs_offset) / sizeof(PRL_PARAM_DESC_T))
        return PRL_MGR_FMT_ERR;

    size_t descs_end = descs_offset + h->desc_count * sizeof(PRL_PARAM_DESC_T);
    if (descs_end > SIZE_MAX - (h->data_align - 1U)) return PRL_MGR_FMT_ERR;

    size_t data_offset = prl_mgr_utils_align_up(descs_end, h->data_align);
    if (h->data_size > SIZE_MAX - data_offset) return PRL_MGR_FMT_ERR;

    size_t total_size = data_offset + h->data_size;
    OSADDRESS addr;
    PRL_MGR_STATUS_T s = prl_mgr_utils_alloc_shared(total_size, &addr);
    if (s != PRL_MGR_SUCCESS) return s;

    uint8_t *base = (uint8_t *)(uintptr_t)addr;
    PRL_PARAMS_CONTEXT_T *ctx = (PRL_PARAMS_CONTEXT_T *)base;
    ctx->descs = (PRL_PARAM_DESC_T *)(base + descs_offset);
    ctx->data = base + data_offset;
    ctx->desc_count = h->desc_count;
    *out = ctx;
    *shared_size = total_size;
    return PRL_MGR_SUCCESS;
}

static PRL_MGR_STATUS_T verify_crc(int fd, const PRL_PARAMS_IMAGE_HEADER *h)
{
    /* FIX: the read buffer is outside the loop, not allocated per iteration. */
    uint8_t buffer[256];
    uint32_t crc = ose_crc32(CRC32_INIT, (const unsigned char *)h,
                             (int)offsetof(PRL_PARAMS_IMAGE_HEADER, crc));
    for (;;) {
        size_t nread;
        PRL_MGR_STATUS_T s = prl_mgr_utils_read(fd, buffer, sizeof(buffer), &nread);
        if (s != PRL_MGR_SUCCESS) return s;
        if (nread == 0U) break;
        crc = ose_crc32(crc, buffer, (int)nread);
    }
    return crc == h->crc ? PRL_MGR_SUCCESS : PRL_MGR_CORRUPTED_ERR;
}

static PRL_MGR_STATUS_T load_header(int fd, PRL_PARAMS_IMAGE_HEADER *h,
                                    size_t file_size)
{
    PRL_MGR_STATUS_T s = prl_mgr_utils_read_exact(fd, h, sizeof(*h));
    if (s != PRL_MGR_SUCCESS) return s;

    if (h->magic != PRL_PARAMS_SIGNATURE || h->desc_count == 0U ||
        h->data_size == 0U || h->data_align == 0U ||
        h->data_align > REGION_ALIGN ||
        (h->data_align & (h->data_align - 1U)) != 0U)
        return PRL_MGR_FMT_ERR;

    /* uint16_t IDs are dense descriptor indices: valid indices 0..65535. */
    if (h->desc_count > (uint32_t)UINT16_MAX + UINT32_C(1))
        return PRL_MGR_FMT_ERR;

    if (h->desc_offset < sizeof(*h) || h->desc_offset > file_size ||
        h->data_offset < sizeof(*h) || h->data_offset > file_size)
        return PRL_MGR_FMT_ERR;

    /* Check both section ends without overflowing and reject overlap. */
    bool desc_first = h->desc_offset < h->data_offset;
    size_t desc_limit = desc_first ? h->data_offset : file_size;
    size_t data_limit = desc_first ? file_size : h->desc_offset;
    if (h->desc_count >
            (desc_limit - h->desc_offset) / sizeof(PRL_PARAM_IMAGE_DESC_T) ||
        h->data_size > data_limit - h->data_offset)
        return PRL_MGR_FMT_ERR;

    return PRL_MGR_SUCCESS;
}

/* On error, free the allocation. The image must not change during this load. */
static PRL_MGR_STATUS_T load_context(int fd, PRL_PARAMS_CONTEXT_T **out,
                                     size_t *shared_size)
{
    off_t file_size;
    PRL_MGR_STATUS_T s = prl_mgr_utils_file_size(fd, &file_size);
    if (s != PRL_MGR_SUCCESS) return s;
    if (file_size < 0 || (uintmax_t)file_size > SIZE_MAX)
        return PRL_MGR_ERR_FILE_SIZE;

    PRL_PARAMS_IMAGE_HEADER h;
    s = load_header(fd, &h, (size_t)file_size);
    if (s != PRL_MGR_SUCCESS) return s;

    s = verify_crc(fd, &h);
    if (s != PRL_MGR_SUCCESS) return s;

    PRL_PARAMS_CONTEXT_T *ctx;
    size_t size;
    s = alloc_context(&h, &ctx, &size);
    if (s != PRL_MGR_SUCCESS) return s;

    s = load_descs(fd, &h, ctx);
    if (s != PRL_MGR_SUCCESS) return s | free_context(ctx, size);

    s = load_data(fd, &h, ctx);
    if (s != PRL_MGR_SUCCESS) return s | free_context(ctx, size);

    *out = ctx;
    *shared_size = size;
    return PRL_MGR_SUCCESS;
}

PRL_MGR_STATUS_T prl_mgr_init_params(const char *path)
{
    static bool published = false;
    if (published) return PRL_MGR_ALREADY_INIT;
    if (path == NULL) return PRL_MGR_NULL_ARG;

    int fd;
    PRL_MGR_STATUS_T s = prl_mgr_utils_open(&fd, path, O_RDONLY, 0);
    if (s != PRL_MGR_SUCCESS) return s;

    PRL_PARAMS_CONTEXT_T *ctx;
    size_t shared_size;
    s = load_context(fd, &ctx, &shared_size);
    if (s != PRL_MGR_SUCCESS) return s | prl_mgr_utils_close(fd);

    s = prl_mgr_utils_close(fd);
    if (s != PRL_MGR_SUCCESS) return s | free_context(ctx, shared_size);

    s = prl_mgr_utils_set_envp(PRL_PARAMS_CTX_ENV_NAME, ctx);
    if (s != PRL_MGR_SUCCESS) return s | free_context(ctx, shared_size);

    published = true;
    return PRL_MGR_SUCCESS;
}
