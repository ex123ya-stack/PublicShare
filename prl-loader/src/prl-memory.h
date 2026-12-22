#ifndef PRL_MEMORY_H
#define PRL_MEMORY_H

#include <stddef.h>

/* Вернуть начало общего региона размером не менее size, выровненное
 * на alignment, либо NULL. Указатель должен быть пригоден для free ниже.
 * Выделение не публикует ENV и не меняет состояние других модулей. */
void *prl_shared_alloc(size_t size, size_t alignment);

/* Освобождает только неопубликованный регион при откате загрузки. */
void prl_shared_free(void *base);

#endif
