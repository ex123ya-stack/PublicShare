/* Сборка без заголовков менеджера. Проверяем контракт самого потока. */
#include "params-lib-reader.h"
#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    PRL_READER_T r = PRL_READER_INIT;
    char path[] = "./build/reader-XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0);
    uint32_t crc = 42U;
    assert(prl_reader_open(&r, path) == 0);
    assert(prl_reader_finish(&r, &crc) == 0 && crc == 0U);
    assert(prl_reader_close(&r) == 0);

    /* Эталон 123456789. Вставка ABCD исключается, пропущенные 45 и
     * автоматически дочитанные 89 обязательно участвуют в CRC. */
    assert(write(fd, "123ABCD456789", 13U) == 13);
    assert(close(fd) == 0);
    assert(prl_reader_open(&r, path) == 0);
    assert(prl_reader_open(&r, path) == EBUSY);
    assert(r.size == 13U && r.bytes_read == 0U);

    char buf[4];
    assert(prl_reader_read(&r, NULL, 0U) == 0);
    assert(prl_reader_read(&r, buf, 3U) == 0 && memcmp(buf, "123", 3U) == 0);
    assert(prl_reader_read_raw(&r, buf, 4U) == 0 && memcmp(buf, "ABCD", 4U) == 0);
    assert(prl_reader_skip(&r, 2U) == 0 && r.bytes_read == 9U);
    assert(prl_reader_read(&r, buf, 2U) == 0 && memcmp(buf, "67", 2U) == 0);
    assert(prl_reader_finish(&r, &crc) == 0 && crc == UINT32_C(0xCBF43926));
    assert(r.bytes_read == r.size);
    crc = 0U;
    assert(prl_reader_finish(&r, &crc) == 0 && crc == UINT32_C(0xCBF43926));
    assert(prl_reader_read(&r, buf, 1U) == EINVAL);
    assert(prl_reader_close(&r) == 0);
    assert(prl_reader_close(&r) == 0);

    /* Запрос вне файла не должен сдвинуть позицию или выдать частичный CRC. */
    assert(prl_reader_open(&r, path) == 0);
    assert(prl_reader_skip(&r, SIZE_MAX) == PRL_READER_TRUNCATED);
    assert(r.bytes_read == 0U);
    assert(prl_reader_finish(&r, &crc) == EINVAL);
    assert(prl_reader_close(&r) == 0);

    /* Реальный EOF после успешного fstat. */
    assert(prl_reader_open(&r, path) == 0);
    assert(truncate(path, 2) == 0);
    assert(prl_reader_read(&r, buf, sizeof(buf)) == PRL_READER_TRUNCATED);
    assert(r.bytes_read == 2U);
    assert(prl_reader_finish(&r, &crc) == EINVAL);
    assert(prl_reader_close(&r) == 0);
    assert(unlink(path) == 0);
    return 0;
}
