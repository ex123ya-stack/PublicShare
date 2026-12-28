#ifndef PARAMS_LIB_MANAGER_UTILS_H
#define PARAMS_LIB_MANAGER_UTILS_H
#include "params-lib-manager.h"
#include <stddef.h>
#include <sys/types.h>
#include <ose.h>
#include <ose_mm.h>
#define PRL_MGR_ALLOC_ALIGN 4096U
PRL_MGR_STATUS_T prl_mgr_utils_open(int *fd, const char *path, int flags, mode_t mode);
PRL_MGR_STATUS_T prl_mgr_utils_close(int fd);
PRL_MGR_STATUS_T prl_mgr_utils_file_size(int fd, off_t *file_size);
PRL_MGR_STATUS_T prl_mgr_utils_seek(int fd, off_t offset, int whence);
PRL_MGR_STATUS_T prl_mgr_utils_read(int fd, void *buffer, size_t size, size_t *nread);
PRL_MGR_STATUS_T prl_mgr_utils_read_exact(int fd, void *buffer, size_t size);
PRL_MGR_STATUS_T prl_mgr_utils_alloc_shared(size_t size, OSADDRESS *addr);
PRL_MGR_STATUS_T prl_mgr_utils_free_shared(OSADDRESS addr, size_t size);
PRL_MGR_STATUS_T prl_mgr_utils_set_envp(PROCESS pid, const char *name, void *context);
PRL_MGR_STATUS_T prl_mgr_utils_verify_crc(int fd);
size_t prl_mgr_utils_align_up(size_t size, size_t alignment);
#endif
