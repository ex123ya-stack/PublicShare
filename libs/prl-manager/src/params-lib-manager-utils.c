#include "params-lib-manager-utils.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/* Для OSE необходимо задать флаги общей памяти, доступной по одинаковому адресу. */
#ifndef PRL_MGR_SHARED_MMAP_FLAGS
#error "Define PRL_MGR_SHARED_MMAP_FLAGS for your target OSE configuration"
#endif

PRL_MGR_STATUS_T prl_mgr_utils_open(int *fd, const char *path, int flags, mode_t mode)
{
    int result;
    do {
        result = open(path, flags, mode);
    } while (result < 0 && errno == EINTR);
    if (result < 0) {
        return PRL_MGR_ERR_FILE_OPEN;
    }
    *fd = result;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_close(int fd)
{
    /* Повторный вызов close небезопасен: дескриптор уже мог быть освобождён. */
    return close(fd) == 0 ? PRL_MGR_SUCCESS : PRL_MGR_ERR_FILE_CLOSE;
}
PRL_MGR_STATUS_T prl_mgr_utils_file_size(int fd, off_t *file_size)
{
    struct stat stat_info;
    int result;
    do {
        result = fstat(fd, &stat_info);
    } while (result < 0 && errno == EINTR);
    if (result < 0) {
        return PRL_MGR_ERR_FILE_STAT;
    }
    *file_size = stat_info.st_size;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_seek(int fd, off_t offset, int whence)
{
    off_t result;
    do {
        result = lseek(fd, offset, whence);
    } while (result == (off_t)-1 && errno == EINTR);
    return result == (off_t)-1 ? PRL_MGR_ERR_FILE_SEEK : PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_read(int fd, void *buffer, size_t size, size_t *nread)
{
    if (!size) { *nread = 0; return PRL_MGR_SUCCESS; }
    if (size > (size_t)SSIZE_MAX) {
        size = (size_t)SSIZE_MAX;
    }
    ssize_t result;
    do {
        result = read(fd, buffer, size);
    } while (result < 0 && errno == EINTR);
    if (result < 0) {
        return PRL_MGR_ERR_FILE_READ;
    }
    *nread = (size_t)result;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_read_exact(int fd, void *buffer, size_t size)
{
    uint8_t *ptr = (uint8_t *)buffer;
    while (size) {
        size_t nread;
        PRL_MGR_STATUS_T status = prl_mgr_utils_read(fd, ptr, size, &nread);
        if (status != PRL_MGR_SUCCESS) {
            return status;
        }
        if (!nread) {
            return PRL_MGR_ERR_FILE_READ;
        }
        ptr += nread;
        size -= nread;
    }
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_alloc_shared(size_t size, OSADDRESS *addr)
{
    /* Для OSE заменить mmap, если используется другой интерфейс выделения памяти. */
    void *ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, PRL_MGR_SHARED_MMAP_FLAGS, -1, 0);
    if (ptr == MAP_FAILED) {
        return PRL_MGR_ERR_MM_ALLOC;
    }
    const uintptr_t address = (uintptr_t)ptr;
    const OSADDRESS shared_addr = (OSADDRESS)address;
    if (!ptr || (uintptr_t)shared_addr != address) {
        PRL_MGR_STATUS_T status = PRL_MGR_ERR_MM_ALLOC;
        if (munmap(ptr, size) != 0) {
            status |= PRL_MGR_ERR_MM_FREE;
        }
        return status;
    }
    *addr = shared_addr;
    return PRL_MGR_SUCCESS;
}
PRL_MGR_STATUS_T prl_mgr_utils_free_shared(OSADDRESS addr, size_t size)
{
    /* Для OSE адаптировать вызов, если память освобождается только по адресу. */
    return munmap((void *)(uintptr_t)addr, size) == 0 ? PRL_MGR_SUCCESS : PRL_MGR_ERR_MM_FREE;
}
PRL_MGR_STATUS_T prl_mgr_utils_set_envp(PROCESS pid, const char *name, void *context)
{
    /* По соглашению проекта ненулевой результат set_envp означает успех. */
    return set_envp(pid, name, context) ? PRL_MGR_SUCCESS : PRL_MGR_ERR_ENV_SET;
}
size_t prl_mgr_utils_align_up(size_t size, size_t alignment)
{
    const size_t mask = alignment - 1U;
    return (size + mask) & ~mask;
}

/* Проверка CRC всего файла, включая контрольную сумму в конце. */
PRL_MGR_STATUS_T prl_mgr_utils_verify_crc(int fd)
{
    uint8_t buffer[256];
    uint32_t crc = CRC32_INIT;
    PRL_MGR_STATUS_T status = prl_mgr_utils_seek(fd, 0, SEEK_SET);
    if (status != PRL_MGR_SUCCESS) {
        return status;
    }
    for (;;) {
        size_t nread;
        status = prl_mgr_utils_read(fd, buffer, sizeof(buffer), &nread);
        if (status != PRL_MGR_SUCCESS) {
            return status;
        }
        if (nread == 0U) {
            break;
        }
        crc = ose_crc32(crc, buffer, (int)nread);
    }
    return crc == CRC32_GOOD ? PRL_MGR_SUCCESS : PRL_MGR_ERR_CORRUPTED;
}
