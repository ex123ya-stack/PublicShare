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

/* Функции возвращают 0 при успехе, положительный код errno при ошибке
 * системного вызова или одно из двух отрицательных значений ниже. */
enum {
    PRL_READER_TRUNCATED = -1, /* Запрос за границей или неожиданный EOF. */
    PRL_READER_TOO_LARGE = -2  /* Размер не представим в uint32_t. */
};

int prl_reader_open(PRL_READER_T *reader, const char *path);

/* Чтение ровно size байт. При сбое ввода буфер может быть заполнен частично.
 * После ошибки чтения или пропуска разрешено только закрыть файл. */
int prl_reader_read(PRL_READER_T *reader, void *dst, size_t size);

/* Прочитать и исключить из CRC (поле эталонной контрольной суммы). */
int prl_reader_read_raw(PRL_READER_T *reader, void *dst, size_t size);

/* Относительный пропуск вперёд. Все пропущенные байты входят в CRC. */
int prl_reader_skip(PRL_READER_T *reader, size_t size);

/* Дочитать остаток с CRC. Повторный finish возвращает тот же результат.
 * Файл остаётся открытым, дальнейшие операции чтения запрещены. */
int prl_reader_finish(PRL_READER_T *reader, uint32_t *crc);

/* Закрыть даже при ошибке загрузки. Повторный close безопасен. */
int prl_reader_close(PRL_READER_T *reader);

#endif
