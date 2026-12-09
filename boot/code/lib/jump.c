/*
 * jump.c - leave the bootloader for an application (Chapter 3).
 */
#include "stm32g4xx.h"
#include "jump.h"

void jump_to(uint32_t vectors)
{
    const uint32_t *vt = (const uint32_t *)vectors;

    /* No interrupt may reach the application before it is ready for
     * it: SysTick off, every NVIC line disabled and not pending
     * (PM0214 §4.3, §4.5). PRIMASK stays 0, as after a reset. */
    SysTick->CTRL = 0;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
    for (unsigned i = 0; i < 8; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFu;
        NVIC->ICPR[i] = 0xFFFFFFFFu;
    }
    __DSB();
    __ISB();

    /* Its vector table, its stack, its reset handler. Both words are
     * read before MSP changes. */
    uint32_t sp = vt[0], reset = vt[1];
    SCB->VTOR = vectors;
    __DSB();
    __set_MSP(sp);
    ((void (*)(void))reset)();
    for (;;) {                          /* not reached */
    }
}
