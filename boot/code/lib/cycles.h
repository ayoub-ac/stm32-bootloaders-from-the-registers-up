/* cycles.h - the core's cycle counter in the DWT unit (RM0440
 * §47.13): a 32-bit count of 170 MHz clock cycles that wraps every
 * 25.3 s. The book's stopwatch (Chapter 1). TRCENA in DEMCR powers
 * the DWT; CYCCNTENA starts the count. */
#ifndef CYCLES_H
#define CYCLES_H

#include "stm32g4xx.h"

static inline void cycles_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static inline uint32_t cycles_now(void)
{
    return DWT->CYCCNT;
}

static inline void cycles_wait(uint32_t n)
{
    uint32_t t0 = DWT->CYCCNT;
    while (DWT->CYCCNT - t0 < n) {
    }
}

#endif
