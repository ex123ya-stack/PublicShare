#ifndef TEST_OSE_H
#define TEST_OSE_H

/* Только для тестов без OSE SDK. */
typedef int OSBOOLEAN;
OSBOOLEAN set_envp(int pid, const char *name, void *value);

#endif
