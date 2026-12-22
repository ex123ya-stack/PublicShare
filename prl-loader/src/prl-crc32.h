#ifndef PRL_CRC32_H
#define PRL_CRC32_H

#include <stddef.h>
#include <stdint.h>

/* Первый вызов с 0, следующие с предыдущим результатом, как zlib.crc32. */
uint32_t prl_crc32_update(uint32_t crc, const void *data, size_t size);

#endif
