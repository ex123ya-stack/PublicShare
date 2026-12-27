#include "params-lib-manager-utils.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ose.h>

/* OSE ADAPTATION: define real flags for a shared mapping visible at same address. */
#ifndef PRL_MGR_SHARED_MMAP_FLAGS
#error "Define PRL_MGR_SHARED_MMAP_FLAGS for your target OSE configuration"
#endif

PRL_MGR_STATUS_T prl_mgr_utils_open(int *fd, const char *path, int flags, mode_t mode)
{
    if (!fd || !path) return PRL_MGR_NULL_ARG;
    int r;
    do { r = open(path, flags, mode); } while (r < 0 && errno == EINTR);
    if (r < 0) return PRL_MGR_ERR_FILE_OPEN;
    *fd = r;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_close(int fd)
{
    /* Do not retry close blindly: the descriptor may already be released. */
    return close(fd) == 0 ? PRL_MGR_SUCCESS : PRL_MGR_ERR_FILE_CLOSE;
}
PRL_MGR_STATUS_T prl_mgr_utils_file_size(int fd, size_t *file_size)
{
    if (!file_size) return PRL_MGR_NULL_ARG;
    struct stat st; int r;
    do { r = fstat(fd, &st); } while (r < 0 && errno == EINTR);
    if (r < 0) return PRL_MGR_ERR_FILE_STAT;
    if (st.st_size < 0 || (uintmax_t)st.st_size > SIZE_MAX) return PRL_MGR_ERR_FILE_SIZE;
    *file_size = (size_t)st.st_size;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_seek(int fd, size_t offset)
{
    off_t pos = (off_t)offset;
    if (pos < 0 || (uintmax_t)pos != (uintmax_t)offset) return PRL_MGR_ERR_FILE_SEEK;
    off_t r;
    do { r = lseek(fd, pos, SEEK_SET); } while (r == (off_t)-1 && errno == EINTR);
    return r == pos ? PRL_MGR_SUCCESS : PRL_MGR_ERR_FILE_SEEK;
}
PRL_MGR_STATUS_T prl_mgr_utils_read(int fd, void *buffer, size_t size, size_t *nread)
{
    if (!nread || (!buffer && size)) return PRL_MGR_NULL_ARG;
    if (!size) { *nread = 0; return PRL_MGR_SUCCESS; }
    if (size > (size_t)SSIZE_MAX) size = (size_t)SSIZE_MAX;
    ssize_t r;
    do { r = read(fd, buffer, size); } while (r < 0 && errno == EINTR);
    if (r < 0) return PRL_MGR_ERR_FILE_READ;
    *nread = (size_t)r;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_read_exact(int fd, void *buffer, size_t size)
{
    if (!buffer && size) return PRL_MGR_NULL_ARG;
    uint8_t *p = (uint8_t *)buffer;
    while (size) {
        size_t n; PRL_MGR_STATUS_T s = prl_mgr_utils_read(fd, p, size, &n);
        if (s != PRL_MGR_SUCCESS) return s;
        if (!n) return PRL_MGR_ERR_FILE_READ;
        p += n; size -= n;
    }
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_alloc_shared(size_t size, OSADDRESS *addr)
{
    if (!addr) return PRL_MGR_NULL_ARG;
    if (!size) return PRL_MGR_ERR_MM_ALLOC;
    /* OSE ADAPTATION: replace mmap if target uses a different memory API. */
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, PRL_MGR_SHARED_MMAP_FLAGS, -1, 0);
    if (p == MAP_FAILED) return PRL_MGR_ERR_MM_ALLOC;
    uintptr_t u = (uintptr_t)p; OSADDRESS a = (OSADDRESS)u;
    if (!p || u % PRL_MGR_ALLOC_ALIGN || (uintptr_t)a != u) {
        PRL_MGR_STATUS_T s = PRL_MGR_ERR_MM_ALLOC;
        if (munmap(p, size) != 0) s |= PRL_MGR_ERR_MM_FREE;
        return s;
    }
    *addr = a;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_free_shared(OSADDRESS addr, size_t size)
{
    /* OSE ADAPTATION: replace if target frees by address only. */
    return munmap((void *)(uintptr_t)addr, size) == 0 ? PRL_MGR_SUCCESS : PRL_MGR_ERR_MM_FREE;
}
PRL_MGR_STATUS_T prl_mgr_utils_set_envp(const char *name, void *context)
{
    if (!name || !context) return PRL_MGR_NULL_ARG;
    /* Project convention: nonzero set_envp() result means success. */
    return set_envp(0, name, context) ? PRL_MGR_SUCCESS : PRL_MGR_ERR_ENV_SET;
}
size_t prl_mgr_utils_align_up(size_t size, size_t alignment)
{
    size_t mask = alignment - 1U;
    return (size + mask) & ~mask;
}
