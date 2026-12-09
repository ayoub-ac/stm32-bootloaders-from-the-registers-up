#ifndef APP_H
#define APP_H
#include <stdint.h>

void     app_init(void);        /* watchdog, 170 MHz clock, console */
int      app_slot(void);        /* 0 = A, 1 = B */
uint32_t app_version(void);     /* from this image's header */
int      app_confirm(void);     /* 1 confirmed now, 0 nothing to do,
                                   -1 flash error */
#endif
