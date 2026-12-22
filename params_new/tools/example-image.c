/* Собирать целевым компилятором. Секция не содержит указателей. */
#include "params-lib-param-image.h"

typedef struct {
    PRL_PARAMS_IMAGE_HEADER header;
    PRL_PARAM_IMAGE_DESC_T descs[2];
    uint8_t values[8];
} EXAMPLE_IMAGE_T;

__attribute__((section(".prl_image"), used))
const EXAMPLE_IMAGE_T example = {
    .header = {
        .magic = PRL_PARAMS_SIGNATURE,
        .desc_count = 2,
        .data_align = 64,
        .desc_offset = offsetof(EXAMPLE_IMAGE_T, descs),
        .data_offset = offsetof(EXAMPLE_IMAGE_T, values),
        .data_size = sizeof(example.values),
        .crc = 0 /* Заполняет patch_crc.py после objcopy. */
    },
    .descs = {
        {.offset = 4, .size = 4, .flags = 0x0180},
        {.offset = 0, .size = 2, .flags = 1}
    },
    .values = {0, 1, 2, 3, 4, 5, 6, 7}
};
