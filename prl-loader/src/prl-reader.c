#include "prl-reader.h"
#include "prl-crc32.h"

#include <errno.h>
#include <unistd.h>

PRL_MGR_STATUS_T prl_read_exact(int fd, void *dst, size_t size)
{
    unsigned char *bytes = dst;
    size_t done = 0U;

    while (done < size) {
        /* Ограничиваем один запрос к read(). Большой блок всё равно
         * пишется прямо в целевую память без промежуточного буфера. */
        const size_t left = size - done;
        const size_t chunk = (left > 16384U) ? 16384U : left;
        const ssize_t n = read(fd, &bytes[done], chunk);

        if (n > 0) {
            done += (size_t)n;
        } else if (n == 0) {
            return PRL_MGR_ERR_TRUNCATED;
        } else if (errno != EINTR) {
            return PRL_MGR_ERR_READ;
        } else {
            /* EINTR до передачи данных. Повторяем тот же запрос. */
        }
    }
    return PRL_MGR_OK;
}

PRL_MGR_STATUS_T prl_reader_read(PRL_READER_T *reader, void *dst, size_t size)
{
    if (size > SIZE_MAX - reader->position) {
        return PRL_MGR_ERR_IMAGE;
    }

    const PRL_MGR_STATUS_T status = prl_read_exact(reader->fd, dst, size);
    if (status == PRL_MGR_OK) {
        reader->crc = prl_crc32_update(reader->crc, dst, size);
        reader->position += size;
    }
    return status;
}

PRL_MGR_STATUS_T prl_reader_advance(PRL_READER_T *reader, size_t offset)
{
    /* Вплотную расположенные секции не требуют ни одного вызова read().
     * Для файлового padding lseek не подходит, CRC покрывает и эти байты. */
    unsigned char padding[64];
    if (offset < reader->position) {
        return PRL_MGR_ERR_IMAGE;
    }

    while (reader->position < offset) {
        const size_t left = offset - reader->position;
        const size_t size = (left < sizeof(padding)) ? left : sizeof(padding);
        const PRL_MGR_STATUS_T status = prl_reader_read(reader, padding, size);
        if (status != PRL_MGR_OK) {
            return status;
        }
    }
    return PRL_MGR_OK;
}
