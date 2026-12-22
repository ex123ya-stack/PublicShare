#ifndef NAV_TYPES_H
#define NAV_TYPES_H
#include <stdint.h>
#define CRITICAL 0x80U
typedef struct {
    uint32_t timeout;
    int16_t limits[2];
} NAV_CONFIG_T;
#endif
