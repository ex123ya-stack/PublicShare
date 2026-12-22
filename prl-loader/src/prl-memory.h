#ifndef PRL_MEMORY_H
#define PRL_MEMORY_H

#include <stddef.h>
#include <stdbool.h>

/* При успехе вернуть true и записать в *base начало общего региона размером не менее size, выровненное
 * на alignment. При ошибке вернуть false и оставить *base равным NULL. Указатель должен быть пригоден для free ниже.
 * Выделение не публикует ENV и не меняет состояние других модулей. */
bool prl_shared_alloc(size_t size, size_t alignment, void **base);

/* Освобождает только неопубликованный регион при откате загрузки.
 * false означает, что освобождение не подтверждено. */
bool prl_shared_free(void *base);

#endif
