#ifndef PARAMS_LIB_PARAM_IMAGE_H
#define PARAMS_LIB_PARAM_IMAGE_H
#include "params-lib-param-types.h"
#include <stddef.h>

#define PRL_PARAMS_SIGNATURE 0xDEF1412U

/* Смещения секций отсчитываются от начала файла. */
typedef struct {
    uint32_t magic;
    uint16_t desc_count;
    uint16_t data_align;
    uint32_t desc_offset;
    uint32_t data_offset;
    uint32_t data_size;
    uint32_t crc;
} PRL_PARAMS_IMAGE_HEADER;

/* Смещение значения отсчитывается от начала данных. */
typedef struct {
    uint32_t offset;
    PRL_PARAM_SIZE_T size;
    PRL_PARAM_FLAGS_T flags;
} PRL_PARAM_IMAGE_DESC_T;

_Static_assert(sizeof(PRL_PARAMS_IMAGE_HEADER) == 24U, "Header ABI");
_Static_assert(offsetof(PRL_PARAMS_IMAGE_HEADER, crc) == 20U, "CRC offset");
_Static_assert(sizeof(PRL_PARAM_IMAGE_DESC_T) == 8U, "Descriptor ABI");
#endif
