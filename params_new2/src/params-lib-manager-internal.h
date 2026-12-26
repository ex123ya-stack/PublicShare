#ifndef PRL_MANAGER_INTERNAL_H
#define PRL_MANAGER_INTERNAL_H

#include "params-lib-manager.h"
#include <ose.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int fd;
    size_t file_size;
    size_t pos;
    uint32_t crc;
} PRL_MGR_LOAD_STATE_T;

/* On success open owns a descriptor; close exactly once.
 * On failure open rolls back any acquired descriptor. */
PRL_MGR_STATUS_T prl_mgr_open(PRL_MGR_LOAD_STATE_T *state, const char *path);
PRL_MGR_STATUS_T prl_mgr_close(PRL_MGR_LOAD_STATE_T *state);

/* Exact forward reads. read and skip include bytes in CRC; raw does not.
 * Any read failure terminates the load; pos tracks actual bytes consumed. */
PRL_MGR_STATUS_T prl_mgr_read_raw(PRL_MGR_LOAD_STATE_T *state, void *dst, size_t size);
PRL_MGR_STATUS_T prl_mgr_read(PRL_MGR_LOAD_STATE_T *state, void *dst, size_t size);
PRL_MGR_STATUS_T prl_mgr_skip(PRL_MGR_LOAD_STATE_T *state, size_t size);

/* Update CRC from an already read buffer; does not change file position. */
void prl_mgr_update_crc(PRL_MGR_LOAD_STATE_T *state, const void *src, size_t size);

/* При отказе выделения *addr не меняется. Нулевой адрес можно освобождать. */
PRL_MGR_STATUS_T prl_mgr_alloc_shared(size_t size, OSADDRESS *addr);
PRL_MGR_STATUS_T prl_mgr_free_shared(OSADDRESS addr);

/* alignment — ненулевая степень двойки. value + mask должно помещаться в size_t. */
static inline size_t prl_mgr_align_up(size_t value, size_t alignment)
{
    const size_t mask = alignment - 1U;
    return (value + mask) & ~mask;
}

#endif
