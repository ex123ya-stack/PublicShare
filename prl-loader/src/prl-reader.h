#ifndef PRL_READER_H
#define PRL_READER_H

#include "params-lib-manager.h"
#include <stddef.h>
#include <stdint.h>

/* Временное состояние одной загрузки. Все позиции отсчитываются от начала
 * файла. Никаких ссылок на reader в общей памяти не остаётся. */
typedef struct {
    int fd;
    uint32_t crc;
    size_t position;
} PRL_READER_T;

/* Чтение без CRC нужно для заголовка, где поле crc надо обнулить. */
PRL_MGR_STATUS_T prl_read_exact(int fd, void *dst, size_t size);

/* Прочитать ровно size байтов, учесть их в CRC и сдвинуть позицию.
 * После ошибки вся загрузка прерывается, продолжать с тем же reader нельзя. */
PRL_MGR_STATUS_T prl_reader_read(PRL_READER_T *reader, void *dst, size_t size);

/* Дойти до файлового смещения, включая пропущенные байты в CRC. */
PRL_MGR_STATUS_T prl_reader_advance(PRL_READER_T *reader, size_t offset);

#endif
