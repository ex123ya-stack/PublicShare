/* Сборка без заголовков менеджера. Проверяем контракт самого потока. */
#include "crc-reader.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    CRC_READER_T r = CRC_READER_INIT;
    char path[] = "./build/reader-XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0);
    uint32_t crc = 42U;
    assert(crc_reader_open(&r, path) == CRC_READER_OK);
    assert(crc_reader_finish(&r, &crc) == CRC_READER_OK && crc == 0U);
    assert(crc_reader_close(&r) == CRC_READER_OK);

    /* Эталон 123456789. Вставка ABCD исключается, пропущенные 45 и
     * автоматически дочитанные 89 обязательно участвуют в CRC. */
    assert(write(fd, "123ABCD456789", 13U) == 13);
    assert(close(fd) == 0);
    assert(crc_reader_open(&r, path) == CRC_READER_OK);
    assert(crc_reader_open(&r, path) == CRC_READER_ERR_STATE);
    assert(r.size == 13U && r.bytes_read == 0U);

    char buf[4];
    assert(crc_reader_read(&r, NULL, 0U) == CRC_READER_OK);
    assert(crc_reader_read(&r, buf, 3U) == CRC_READER_OK && memcmp(buf, "123", 3U) == 0);
    assert(crc_reader_read_raw(&r, buf, 4U) == CRC_READER_OK && memcmp(buf, "ABCD", 4U) == 0);
    assert(crc_reader_skip(&r, 2U) == CRC_READER_OK && r.bytes_read == 9U);
    assert(crc_reader_read(&r, buf, 2U) == CRC_READER_OK && memcmp(buf, "67", 2U) == 0);
    assert(crc_reader_finish(&r, &crc) == CRC_READER_OK && crc == UINT32_C(0xCBF43926));
    assert(r.bytes_read == r.size);
    crc = 0U;
    assert(crc_reader_finish(&r, &crc) == CRC_READER_OK && crc == UINT32_C(0xCBF43926));
    assert(crc_reader_read(&r, buf, 1U) == CRC_READER_ERR_STATE);
    assert(crc_reader_close(&r) == CRC_READER_OK);
    assert(crc_reader_close(&r) == CRC_READER_OK);

    /* Запрос вне файла не должен сдвинуть позицию или выдать частичный CRC. */
    assert(crc_reader_open(&r, path) == CRC_READER_OK);
    assert(crc_reader_skip(&r, SIZE_MAX) == CRC_READER_ERR_SIZE);
    assert(r.bytes_read == 0U);
    assert(crc_reader_finish(&r, &crc) == CRC_READER_ERR_STATE);
    assert(crc_reader_close(&r) == CRC_READER_OK);

    /* Реальный EOF после успешного fstat. */
    assert(crc_reader_open(&r, path) == CRC_READER_OK);
    assert(truncate(path, 2) == 0);
    assert(crc_reader_read(&r, buf, sizeof(buf)) == CRC_READER_ERR_EOF);
    assert(r.bytes_read == 2U);
    assert(crc_reader_finish(&r, &crc) == CRC_READER_ERR_STATE);
    assert(crc_reader_close(&r) == CRC_READER_OK);
    assert(unlink(path) == 0);
    return 0;
}
