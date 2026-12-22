#include "prl-memory.h"

/* Точки привязки к OSE 5.5. Вставить сюда рабочие вызовы проекта.
 * До этого загрузчик вернёт PRL_MGR_ERR_MEMORY и не затронет ENV.
 * Не подменять общую память обычным malloc() в бортовой сборке. */
bool prl_shared_alloc(size_t size, size_t alignment, void **base)
{
    /* TODO OSE: вызвать ose_mmap с нужными правами для всех модулей.
     * Если размер округляется до страницы, проверить переполнение.
     * Нормализовать ошибку SDK в false. Адрес должен совпадать во всех
     * модулях, поскольку внутри контекста лежат абсолютные указатели. */
    (void)size;
    (void)alignment;
    *base = NULL;
    return false;
}

bool prl_shared_free(void *base)
{
    /* TODO OSE: вызвать ose_mm_free для исходного адреса от ose_mmap.
     * Если SDK сообщает об ошибке, записать её в журнал проекта. */
    (void)base;
    return false; /* Заменить результатом операции OSE. */
}
