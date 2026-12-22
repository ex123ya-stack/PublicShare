#include "params-lib-reader.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef PRL_READER_OSE
#include <ose_spi/checksum.h>
#else
#include <zlib.h>
#endif

/* В OSE хранится промежуточный регистр, zlib возвращает уже инвертированный
 * результат. Разница касается только старта, обновления и финального XOR. */
int prl_reader_open(PRL_READER_T *reader, const char *path)
{
    if ((reader == NULL) || (path == NULL)) {
        return EINVAL;
    }
    if (reader->state != PRL_READER_CLOSED) {
        return EBUSY;
    }

    int fd;
    do {
        fd = open(path, O_RDONLY);
    } while ((fd < 0) && (errno == EINTR));
    if (fd < 0) {
        return errno;
    }

    /* Фиксируем границу до первого read. При отказе сохраняем первичную
     * ошибку и не передаём вызывающему владение незавершённым reader. */
    struct stat info;
    int rc;
    do {
        rc = fstat(fd, &info);
    } while ((rc < 0) && (errno == EINTR));

    int error = 0;
    if (rc < 0) {
        error = errno;
    } else if (!S_ISREG(info.st_mode)) {
        error = EINVAL;
    } else if ((uintmax_t)info.st_size > UINT32_MAX) {
        error = PRL_READER_TOO_LARGE;
    }
    if (error != 0) {
        (void)close(fd);
        return error;
    }

    reader->fd = fd;
    reader->size = (uint32_t)info.st_size;
    reader->bytes_read = 0U;
#ifdef PRL_READER_OSE
    reader->crc = CRC32_INIT;
#else
    reader->crc = 0U;
#endif
    reader->state = PRL_READER_OPEN;
    return 0;
}

/* Любая ошибка чтения запрещает выдачу итоговой CRC частичного образа. */
static int check_request(PRL_READER_T *reader, size_t size)
{
    if ((reader == NULL) || (reader->state != PRL_READER_OPEN)) {
        return EINVAL;
    }
    if (size > reader->size - reader->bytes_read) {
        reader->state = PRL_READER_FAILED;
        return PRL_READER_TRUNCATED;
    }
    return 0;
}

static int read_exact(PRL_READER_T *reader, void *dst, size_t size, bool with_crc)
{
    const int error = check_request(reader, size);
    if (error != 0) {
        return error;
    }
    if ((dst == NULL) && (size != 0U)) {
        reader->state = PRL_READER_FAILED;
        return EINVAL;
    }

    unsigned char *bytes = dst;
    size_t done = 0U;
    while (done < size) {
        /* Ограничение порции гарантирует представимость длины в int OSE.
         * Размер порции не влияет на выделение памяти, читаем прямо в dst. */
        const size_t left = size - done;
        const size_t chunk = (left > 16384U) ? 16384U : left;
        const ssize_t n = read(reader->fd, &bytes[done], chunk);
        if ((n < 0) && (errno == EINTR)) {
            continue;
        }
        if (n <= 0) {
            reader->state = PRL_READER_FAILED;
            return (n == 0) ? PRL_READER_TRUNCATED : errno;
        }

        /* Учитываем только полученные байты, включая короткие чтения. */
        if (with_crc) {
#ifdef PRL_READER_OSE
            reader->crc = ose_crc32(reader->crc, &bytes[done], (int)n);
#else
            reader->crc = (uint32_t)crc32(reader->crc, &bytes[done], (uInt)n);
#endif
        }
        done += (size_t)n;
        reader->bytes_read += (uint32_t)n;
    }
    return 0;
}

int prl_reader_read(PRL_READER_T *reader, void *dst, size_t size)
{
    return read_exact(reader, dst, size, true);
}

int prl_reader_read_raw(PRL_READER_T *reader, void *dst, size_t size)
{
    return read_exact(reader, dst, size, false);
}

int prl_reader_skip(PRL_READER_T *reader, size_t size)
{
    /* Проверяем весь запрос до первого чтения. Padding читаем через тот же
     * путь, что и полезные данные. Никаких операций позиционирования. */
    int error = check_request(reader, size);
    unsigned char scratch[256];
    while ((error == 0) && (size != 0U)) {
        const size_t chunk = (size > sizeof(scratch)) ? sizeof(scratch) : size;
        error = prl_reader_read(reader, scratch, chunk);
        size -= chunk;
    }
    return error;
}

int prl_reader_finish(PRL_READER_T *reader, uint32_t *crc)
{
    if ((reader == NULL) || (crc == NULL)) {
        return EINVAL;
    }
    if (reader->state == PRL_READER_OPEN) {
        const int error = prl_reader_skip(reader, reader->size - reader->bytes_read);
        if (error != 0) {
            return error;
        }
#ifdef PRL_READER_OSE
        reader->crc ^= UINT32_MAX;
#endif
        reader->state = PRL_READER_FINISHED;
    }
    if (reader->state != PRL_READER_FINISHED) {
        return EINVAL;
    }
    *crc = reader->crc;
    return 0;
}

int prl_reader_close(PRL_READER_T *reader)
{
    if (reader == NULL) {
        return EINVAL;
    }
    if (reader->state == PRL_READER_CLOSED) {
        return 0;
    }

    /* Не повторяем close при EINTR: номер fd может уже использоваться
     * другим файлом. Возвращаем ошибку вызывающему коду. */
    const int fd = reader->fd;
    *reader = (PRL_READER_T)PRL_READER_INIT;
    return (close(fd) == 0) ? 0 : errno;
}
