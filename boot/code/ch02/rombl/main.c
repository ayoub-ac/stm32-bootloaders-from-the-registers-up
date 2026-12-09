/* rombl - start ST's bootloader in system memory from this program,
 * as if the chip had booted there: press b on the console. Then
 * tools/rombl.py talks to it at 115200 baud, 8 bits, even parity. */
#include "stm32g4xx.h"
#include "uart.h"
#include "print.h"
#include "clock.h"

#define SYSMEM 0x1FFF0000u      /* RM0440 §5.3.1, Table 28 */

static void start_rom_bootloader(void)
{
    /* AN2606 §4.1: peripheral clocks off, PLL off, interrupts off
     * and none pending. This program never started the PLL. */
    uart_deinit();
    /* PA11 and PA12, the USB pins the ROM also listens on, float on
     * the NUCLEO: weak pull-downs keep noise from looking like USB
     * traffic (Chapter 2, "The ROM never answers"). */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(0xFu << 22)) | (0xAu << 22);
    SysTick->CTRL = 0;
    for (unsigned i = 0; i < 8; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFu;
        NVIC->ICPR[i] = 0xFFFFFFFFu;
    }
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
    /* Map system memory at address 0, as a boot from it would
     * (RM0440 §10.2.1), and take exceptions through its table. */
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    SYSCFG->MEMRMP = (SYSCFG->MEMRMP & ~7u) | 1u;
    SCB->VTOR = 0;
    /* Enter it as a reset would: stack pointer from its word 0,
     * then a branch to the reset handler in word 1. */
    const uint32_t *rom = (const uint32_t *)SYSMEM;
    __set_MSP(rom[0]);
    ((void (*)(void))rom[1])();
}

int main(void)
{
    /* After the ROM's Go command the clocks are the ROM's, not the
     * reset ones: read them instead of assuming 16 MHz. */
    uint32_t hz = clock_sysclk_hz();
    uart_init(hz);
    print("\nrombl: SYSCLK %lu Hz, RCC_CSR 0x%08lx\n",
          (unsigned long)hz, (unsigned long)RCC->CSR);
    RCC->CSR |= RCC_CSR_RMVF;           /* clear the reset flags */
    print("press b to start the ROM bootloader\n");
    for (;;) {
        if (uart_getc_nonblock() == 'b') {
            print("jumping to 0x%08lx\n", (unsigned long)SYSMEM);
            start_rom_bootloader();
        }
    }
}
