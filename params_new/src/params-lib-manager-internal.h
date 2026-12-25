#ifndef PRL_MANAGER_INTERNAL_H
#define PRL_MANAGER_INTERNAL_H

#include "params-lib-manager.h"
#include <ose.h>
#include <stdbool.h>
#include <stddef.h>

bool prl_mgr_read_exact(int fd, unsigned char *dst, size_t size);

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
