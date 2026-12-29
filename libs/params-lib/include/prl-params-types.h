#ifndef PRL_PARAMS_TYPES_H
#define PRL_PARAMS_TYPES_H

#include <stdint.h>

#define PRL_TYPE_OF(key) PRL_TYPE_OF_##key

/* Сначала подключаем определения пользовательских типов. */
#define PRL_PARAMS_INCLUDE_TYPES
#include "prl-schema.def"
#undef PRL_PARAMS_INCLUDE_TYPES

/* Затем объявляем тип каждого параметра. */
#define PRL_PARAM(key, type, flags, default_value) typedef type PRL_TYPE_OF_##key;
#include "prl-schema.def"

#endif
