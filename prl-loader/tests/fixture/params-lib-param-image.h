#ifndef TEST_PARAMS_LIB_PARAM_IMAGE_H
#define TEST_PARAMS_LIB_PARAM_IMAGE_H

/* Минимальный ABI для хостовых тестов. На борту подключать заголовки проекта. */
#include <stdint.h>
typedef uint16_t PRL_PARAM_ID_T;
typedef uint16_t PRL_PARAM_SIZE_T;
typedef uint16_t PRL_PARAM_FLAGS_T;
typedef uint32_t PRL_PARAM_TIME_T;

#define PRL_PARAMS_SIGNATURE 0xDEF1412U

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;
    uint32_t total_size;
    uint32_t desc_offset;
    uint32_t desc_count;
    uint32_t data_offset;
    uint32_t data_size;
    uint32_t data_align;
    uint32_t crc;
} PRL_PARAMS_IMAGE_HEADER;

typedef struct {
    uint32_t offset;
    PRL_PARAM_SIZE_T size;
    PRL_PARAM_FLAGS_T flags;
} PRL_PARAM_IMAGE_DESC_T;
#pragma pack(pop)

#endif
