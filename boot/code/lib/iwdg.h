#ifndef IWDG_H
#define IWDG_H
#include "stm32g4xx.h"

/* The independent watchdog (RM0440 §35.3.2): once started it cannot
 * be stopped, and only a refresh within the timeout avoids a reset.
 * LSI (about 32 kHz) / 32 = 1 kHz; reload 1999: about 2 s. */
static inline void iwdg_start(void)
{
    IWDG->KR = 0xCCCCu;                 /* start */
    IWDG->KR = 0x5555u;                 /* unlock PR and RLR */
    IWDG->PR = 3u;                      /* / 32 */
    IWDG->RLR = 1999u;
    while (IWDG->SR) {                  /* until both are updated */
    }
    IWDG->KR = 0xAAAAu;                 /* reload the counter */
}

static inline void iwdg_kick(void)
{
    IWDG->KR = 0xAAAAu;
}
#endif
