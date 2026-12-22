#ifndef CRC_READER_H
#define CRC_READER_H

#include <stdint.h>
#include <stddef.h>

/* Последовательный POSIX-ридер с CRC32. Только обычные неизменяемые файлы
 * размером до UINT32_MAX. Один владелец, без копирования открытого reader. */
typedef enum {
    CRC_READER_CLOSED = 0,
    CRC_READER_OPEN,
    CRC_READER_FAILED,
    CRC_READER_FINISHED
} CRC_READER_STATE_T;

typedef struct {
    int fd;
    uint32_t size;         /* Размер при открытии. */
    uint32_t bytes_read;   /* Включая skip и read_raw. */
    uint32_t crc;          /* Текущее состояние выбранной реализации CRC. */
    CRC_READER_STATE_T state;
} CRC_READER_T;

/* Перед первым открытием обязательно инициализировать. Поля затем только
 * для чтения. Файл читает и закрывает исключительно reader. */
#define CRC_READER_INIT { .fd = -1, .state = CRC_READER_CLOSED }

/* Все функции возвращают только статусы ридера. */
typedef enum {
    CRC_READER_OK = 0,
    CRC_READER_ERR_ARG,
    CRC_READER_ERR_STATE,
    CRC_READER_ERR_OPEN,
    CRC_READER_ERR_STAT,
    CRC_READER_ERR_READ,
    CRC_READER_ERR_CLOSE,
    CRC_READER_ERR_EOF,
    CRC_READER_ERR_SIZE
} CRC_READER_STATUS_T;

CRC_READER_STATUS_T crc_reader_open(CRC_READER_T *reader, const char *path);

/* Чтение ровно size байт. При сбое ввода буфер может быть заполнен частично.
 * После ошибки чтения или пропуска разрешено только закрыть файл. */
CRC_READER_STATUS_T crc_reader_read(CRC_READER_T *reader, void *dst, size_t size);

/* Прочитать и исключить из CRC (например, поле эталонной контрольной суммы). */
CRC_READER_STATUS_T crc_reader_read_raw(CRC_READER_T *reader, void *dst, size_t size);

/* Относительный пропуск вперёд. Все пропущенные байты входят в CRC. */
CRC_READER_STATUS_T crc_reader_skip(CRC_READER_T *reader, size_t size);

/* Дочитать остаток с CRC. Повторный finish возвращает тот же результат.
 * Файл остаётся открытым, дальнейшие операции чтения запрещены. */
CRC_READER_STATUS_T crc_reader_finish(CRC_READER_T *reader, uint32_t *crc);

/* Закрыть даже при ошибке загрузки. Повторный close безопасен. */
CRC_READER_STATUS_T crc_reader_close(CRC_READER_T *reader);

#endif
