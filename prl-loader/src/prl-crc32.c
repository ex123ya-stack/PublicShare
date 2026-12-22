#include "prl-crc32.h"

/* CRC-32/ISO-HDLC. Побитовая реализация без таблиц и внешних зависимостей.
 * Контрольная строка "123456789" (без NUL) даёт 0xCBF43926. */
uint32_t prl_crc32_update(uint32_t crc, const void *data, size_t size)
{
    const unsigned char *bytes = data;

    /* Снаружи хранится уже инвертированный результат. Снимаем финальную
     * инверсию на входе, чтобы продолжить расчёт с произвольной границы. */
    uint32_t state = crc ^ UINT32_MAX;
    for (size_t i = 0U; i < size; ++i) {
        state ^= bytes[i];
        for (unsigned int bit = 0U; bit < 8U; ++bit) {
            const uint32_t lsb = state & 1U;
            state >>= 1U;
            if (lsb != 0U) {
                state ^= UINT32_C(0xEDB88320);
            }
        }
    }
    return state ^ UINT32_MAX;
}
