#ifndef PARAMS_LIB_READER_H
#define PARAMS_LIB_READER_H

#include <stdint.h>
#include <stddef.h>

/* Независимый от менеджера интерфейс. Только обычные неизменяемые файлы
 * размером до UINT32_MAX. Один владелец, без копирования открытого reader. */
typedef enum {
    PRL_READER_CLOSED = 0,
    PRL_READER_OPEN,
    PRL_READER_FAILED,
    PRL_READER_FINISHED
} PRL_READER_STATE_T;

typedef struct {
    int fd;
    uint32_t size;         /* Размер при открытии. */
    uint32_t bytes_read;   /* Включая skip и read_raw. */
    uint32_t crc;          /* Текущее состояние выбранной реализации CRC. */
    PRL_READER_STATE_T state;
} PRL_READER_T;

/* Перед первым открытием обязательно инициализировать. Поля затем только
 * для чтения. Файл читает и закрывает исключительно reader. */
#define PRL_READER_INIT { .fd = -1, .state = PRL_READER_CLOSED }

/* Все функции возвращают только статусы ридера. */
typedef enum {
    PRL_READER_OK = 0,
    PRL_READER_ERR_ARG,
    PRL_READER_ERR_STATE,
    PRL_READER_ERR_OPEN,
    PRL_READER_ERR_STAT,
    PRL_READER_ERR_READ,
    PRL_READER_ERR_CLOSE,
    PRL_READER_ERR_EOF,
    PRL_READER_ERR_SIZE
} PRL_READER_STATUS_T;

PRL_READER_STATUS_T prl_reader_open(PRL_READER_T *reader, const char *path);

/* Чтение ровно size байт. При сбое ввода буфер может быть заполнен частично.
 * После ошибки чтения или пропуска разрешено только закрыть файл. */
PRL_READER_STATUS_T prl_reader_read(PRL_READER_T *reader, void *dst, size_t size);

/* Прочитать и исключить из CRC (поле эталонной контрольной суммы). */
PRL_READER_STATUS_T prl_reader_read_raw(PRL_READER_T *reader, void *dst, size_t size);

/* Относительный пропуск вперёд. Все пропущенные байты входят в CRC. */
PRL_READER_STATUS_T prl_reader_skip(PRL_READER_T *reader, size_t size);

/* Дочитать остаток с CRC. Повторный finish возвращает тот же результат.
 * Файл остаётся открытым, дальнейшие операции чтения запрещены. */
PRL_READER_STATUS_T prl_reader_finish(PRL_READER_T *reader, uint32_t *crc);

/* Закрыть даже при ошибке загрузки. Повторный close безопасен. */
PRL_READER_STATUS_T prl_reader_close(PRL_READER_T *reader);

#endif
