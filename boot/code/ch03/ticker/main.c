/* ticker - an application for slot A that counts its own SysTick
 * interrupts: how many arrive before it starts SysTick itself, and
 * how many in the one second after. Build it with DEFS=-DNO_VTOR to
 * leave VTOR as the bootloader left it (startup.c). */
#include "stm32g4xx.h"
#include "clock.h"
#include "cycles.h"
#include "print.h"
#include "uart.h"

/* The counter is word TICK_SLOT of this array: 0 normally, 1 with
 * DEFS=-DTICK_SLOT=1, which moves it 4 bytes along in RAM. */
#ifndef TICK_SLOT
#define TICK_SLOT 0
#endif
static volatile uint32_t tick_words[2];
#define ticks tick_words[TICK_SLOT]

void SysTick_Handler(void)
{
    ticks++;
}

int main(void)
{
    clock_init();
    uart_init(APB1_HZ);
    cycles_init();
    print("\nticker: VTOR 0x%08lx, vector table at 0x%08lx\n",
          (unsigned long)SCB->VTOR, (unsigned long)0x08005200u);
    print("ticker: counter at 0x%08lx\n",
          (unsigned long)(uintptr_t)&ticks);
    uint32_t early = ticks;     /* ticks it never asked for */
    print("ticker: %lu ticks before SysTick_Config\n",
          (unsigned long)early);

    ticks = 0;
    SysTick_Config(SYSCLK_HZ / 1000u);
    uint32_t t0 = cycles_now();
    while (cycles_now() - t0 < SYSCLK_HZ) {
    }
    print("ticker: %lu ticks in 1 s\n", (unsigned long)ticks);
    print("done\n");
    for (;;) {
    }
}
