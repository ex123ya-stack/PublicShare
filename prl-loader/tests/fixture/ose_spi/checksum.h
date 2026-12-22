#ifndef TEST_OSE_SPI_CHECKSUM_H
#define TEST_OSE_SPI_CHECKSUM_H

/* Модель контракта OSE для проверки init/update/finalize на Linux.
 * Проверяет код интеграции, но не поведение конкретной версии SDK. */
#include <stdint.h>
#include <zlib.h>

#define CRC32_INIT UINT32_MAX

static inline uint32_t ose_crc32(uint32_t state, const unsigned char *data, int n)
{
    return (uint32_t)crc32(state ^ UINT32_MAX, data, (uInt)n) ^ UINT32_MAX;
}

#endif
