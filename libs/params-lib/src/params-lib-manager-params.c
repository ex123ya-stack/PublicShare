#include "params-lib-manager.h"
#include "params-lib-param-image.h"
#include "params-lib-param-internal.h"
#include "params-lib-manager-utils.h"
#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>


_Static_assert(PRL_MGR_ALLOC_ALIGN > 0U &&
               (PRL_MGR_ALLOC_ALIGN & (PRL_MGR_ALLOC_ALIGN - 1U)) == 0U,
               "Invalid allocation alignment");
_Static_assert(PRL_MGR_ALLOC_ALIGN % _Alignof(PRL_PARAMS_CONTEXT_T) == 0U,
               "Invalid context alignment");
_Static_assert(PRL_MGR_ALLOC_ALIGN % _Alignof(PRL_PARAM_DESC_T) == 0U,
               "Invalid descriptor alignment");

static PRL_MGR_STATUS_T load_data(int fd, const PRL_PARAMS_IMAGE_HEADER *header,
                                  PRL_PARAMS_CONTEXT_T *context)
{
    PRL_MGR_STATUS_T status = prl_mgr_utils_seek(fd, (off_t)header->data_offset, SEEK_SET);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }
    return prl_mgr_utils_read_exact(fd, context->data, header->data_size);
}

static PRL_MGR_STATUS_T load_descs(int fd, const PRL_PARAMS_IMAGE_HEADER *header,
                                   PRL_PARAMS_CONTEXT_T *context)
{
    PRL_MGR_STATUS_T status = prl_mgr_utils_seek(fd, (off_t)header->desc_offset, SEEK_SET);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    for (size_t i = 0; i < header->desc_count; ++i) {
        PRL_PARAM_IMAGE_DESC_T desc;
        status = prl_mgr_utils_read_exact(fd, &desc, sizeof(desc));
        if (status != PRL_MGR_SUCCESS) {
            return status;
        }

        /* Проверка через разность исключает переполнение при сложении смещения и размера. */
        if (desc.size == 0U || desc.offset > header->data_size ||
            desc.size > header->data_size - desc.offset) return PRL_MGR_ERR_FORMAT;

        context->descs[i] = (PRL_PARAM_DESC_T) {
            .offset = desc.offset,
            .info = { .size = desc.size, .flags = desc.flags, .updated_at = 0U }
        };
    }
    return PRL_MGR_SUCCESS;
}

static PRL_MGR_STATUS_T free_context(PRL_PARAMS_CONTEXT_T *context, size_t size)
{
    return prl_mgr_utils_free_shared((OSADDRESS)(uintptr_t)context, size);
}

static PRL_MGR_STATUS_T alloc_context(const PRL_PARAMS_IMAGE_HEADER *header,
                                      PRL_PARAMS_CONTEXT_T **context, size_t *shared_size)
{
    const size_t descs_offset = prl_mgr_utils_align_up(
        sizeof(PRL_PARAMS_CONTEXT_T), _Alignof(PRL_PARAM_DESC_T));
    if (header->desc_count > (SIZE_MAX - descs_offset) / sizeof(PRL_PARAM_DESC_T)) {
        return PRL_MGR_ERR_RANGE;
    }

    const size_t descs_end = descs_offset + header->desc_count * sizeof(PRL_PARAM_DESC_T);
    if (descs_end > SIZE_MAX - (header->data_align - 1U)) {
        return PRL_MGR_ERR_RANGE;
    }

    const size_t data_offset = prl_mgr_utils_align_up(descs_end, header->data_align);
    if (header->data_size > SIZE_MAX - data_offset) {
        return PRL_MGR_ERR_RANGE;
    }

    const size_t total_size = data_offset + header->data_size;
    OSADDRESS addr;
    PRL_MGR_STATUS_T status = prl_mgr_utils_alloc_shared(total_size, &addr);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    uint8_t *base = (uint8_t *)(uintptr_t)addr;
    PRL_PARAMS_CONTEXT_T *new_context = (PRL_PARAMS_CONTEXT_T *)base;
    new_context->descs = (PRL_PARAM_DESC_T *)(base + descs_offset);
    new_context->data = base + data_offset;
    new_context->desc_count = header->desc_count;
    *context = new_context;
    *shared_size = total_size;
    return PRL_MGR_SUCCESS;
}

static PRL_MGR_STATUS_T load_header(int fd, PRL_PARAMS_IMAGE_HEADER *header,
                                    size_t file_size)
{
    PRL_MGR_STATUS_T status = prl_mgr_utils_read_exact(fd, header, sizeof(*header));
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    if (header->magic != PRL_PARAMS_SIGNATURE || header->desc_count == 0U ||
        header->data_size == 0U || header->data_align == 0U ||
        header->data_align > PRL_MGR_ALLOC_ALIGN ||
        (header->data_align & (header->data_align - 1U)) != 0U)
        return PRL_MGR_ERR_FORMAT;

    if (header->desc_offset < sizeof(*header) || header->desc_offset > file_size ||
        header->data_offset < sizeof(*header) || header->data_offset > file_size)
        return PRL_MGR_ERR_FORMAT;

    /* Проверка границ секций без переполнения и исключение их пересечения. */
    const bool desc_first = header->desc_offset < header->data_offset;
    const size_t desc_limit = desc_first ? header->data_offset : file_size;
    const size_t data_limit = desc_first ? file_size : header->desc_offset;
    if (header->desc_count >
            (desc_limit - header->desc_offset) / sizeof(PRL_PARAM_IMAGE_DESC_T) ||
        header->data_size > data_limit - header->data_offset)
        return PRL_MGR_ERR_FORMAT;

    return PRL_MGR_SUCCESS;
}

/* При ошибке выделенная память освобождается. Образ не должен изменяться во время загрузки. */
static PRL_MGR_STATUS_T load_context(int fd, PRL_PARAMS_CONTEXT_T **context,
                                     size_t *shared_size)
{
    off_t file_size;
    PRL_MGR_STATUS_T status = prl_mgr_utils_file_size(fd, &file_size);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }
    if (file_size < 0 || (uintmax_t)file_size > SIZE_MAX) {
        return PRL_MGR_ERR_RANGE;
    }

    PRL_PARAMS_IMAGE_HEADER header;
    if ((size_t)file_size < sizeof(header) + PRL_IMAGE_CRC_SIZE) {
        return PRL_MGR_ERR_FORMAT;
    }
    status = load_header(fd, &header, (size_t)file_size - PRL_IMAGE_CRC_SIZE);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    status = prl_mgr_utils_verify_crc(fd);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    PRL_PARAMS_CONTEXT_T *new_context;
    size_t size;
    status = alloc_context(&header, &new_context, &size);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    status = load_descs(fd, &header, new_context);
    if (status != PRL_MGR_SUCCESS) {
        return status | free_context(new_context, size);
    }

    status = load_data(fd, &header, new_context);
    if (status != PRL_MGR_SUCCESS) {
        return status | free_context(new_context, size);
    }

    *context = new_context;
    *shared_size = size;
    return PRL_MGR_SUCCESS;
}

PRL_MGR_STATUS_T prl_mgr_init_params(const char *path)
{
    static bool published = false;
    if (published) {
        return PRL_MGR_ERR_ALREADY_INIT;
    }
    if (path == NULL) {
        return PRL_MGR_ERR_NULL_ARG;
    }

    int fd;
    PRL_MGR_STATUS_T status = prl_mgr_utils_open(&fd, path, O_RDONLY, 0);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }

    PRL_PARAMS_CONTEXT_T *context;
    size_t shared_size;
    status = load_context(fd, &context, &shared_size);
    if (status != PRL_MGR_SUCCESS) {
        return status | prl_mgr_utils_close(fd);
    }

    status = prl_mgr_utils_close(fd);
    if (status != PRL_MGR_SUCCESS) {
        return status | free_context(context, shared_size);
    }

    status = prl_mgr_utils_set_envp(0, PRL_PARAMS_CTX_ENV_NAME, context);
    if (status != PRL_MGR_SUCCESS) {
        return status | free_context(context, shared_size);
    }

    published = true;
    return PRL_MGR_SUCCESS;
}
