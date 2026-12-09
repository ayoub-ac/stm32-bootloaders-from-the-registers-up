/*
 * boot0 - the smallest bootloader that works: wait half a second on
 * SysTick, check the two words a reset would read, put things back
 * and jump to the program in slot A (Chapter 3). Build it with
 * DEFS=-DKEEP_SYSTICK or DEFS=-DSKIP_VTOR to see what each step of
 * the hand-over is for.
 */
#include "stm32g4xx.h"
#include "layout.h"
#include "print.h"
#include "uart.h"

#define VECTORS (MAP_SLOT_A + MAP_HEADER_SIZE)

static volatile uint32_t boot_ms;

void SysTick_Handler(void)
{
    boot_ms++;
}

int main(void)
{
    uart_init(16000000u);
    SysTick_Config(16000u);                 /* 1 ms at 16 MHz */
    print("\nboot0: waiting 500 ms\n");
    while (boot_ms < 500u) {
    }

    const uint32_t *vt = (const uint32_t *)VECTORS;
    uint32_t sp = vt[0], reset = vt[1];
    print("boot0: slot A: SP 0x%08lx, reset 0x%08lx\n",
          (unsigned long)sp, (unsigned long)reset);
    if (sp < MAP_RAM_ADDR + 8u || sp > MAP_RAM_ADDR + MAP_RAM_SIZE
        || !(reset & 1u) || reset < VECTORS
        || reset >= MAP_SLOT_A + MAP_SLOT_SIZE) {
        print("boot0: no program in slot A\n");
        for (;;) {
        }
    }
    print("boot0: jumping\n");
    uart_deinit();

#ifndef KEEP_SYSTICK
    SysTick->CTRL = 0;                      /* stop it, then */
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;     /* drop a pending tick */
#endif
#ifndef SKIP_VTOR
    SCB->VTOR = VECTORS;
    __DSB();
#endif
    __set_MSP(sp);
    ((void (*)(void))reset)();
    for (;;) {
    }
}
