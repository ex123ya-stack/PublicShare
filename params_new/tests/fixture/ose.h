#ifndef TEST_OSE_H
#define TEST_OSE_H

/* Только для тестов без OSE SDK. */
#include <stddef.h>
#include <stdint.h>
typedef unsigned long OSADDRESS;
typedef uint32_t U32;
typedef int mm_status_t;
#define PRL_PARAMS_REGION "test-region"
#define PRL_PARAMS_ACCESS 3U
#define PRL_PARAMS_OPTIONS 4U
OSADDRESS ose_mmap(const char *name, OSADDRESS addr, size_t size,
                   U32 access, U32 options, mm_status_t *status);
mm_status_t ose_mm_free(OSADDRESS addr);
typedef int OSBOOLEAN;
OSBOOLEAN set_envp(int pid, const char *name, void *value);

#endif
