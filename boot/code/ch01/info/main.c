/* info - what the chip says about itself: identity, flash size,
 * option bytes and what sits at address 0. Runs at the 16 MHz the
 * chip resets with. */
#include "stm32g4xx.h"
#include "uart.h"
#include "print.h"

static const char *const boot_names[] = {
    "main flash", "system memory", "FSMC", "SRAM1", "QUADSPI",
};

int main(void)
{
    uart_init(16000000u);
    print("\ninfo\n");

    uint32_t id = DBGMCU->IDCODE;           /* RM0440 §47.6.1 */
    print("DEV_ID 0x%03lx, REV_ID 0x%04lx\n",
          (unsigned long)(id & 0xFFFu), (unsigned long)(id >> 16));
    print("flash size %u KB\n",
          (unsigned)*(const uint16_t *)FLASHSIZE_BASE);

    uint32_t optr = FLASH->OPTR;            /* RM0440 §5.7.8 */
    print("FLASH_OPTR 0x%08lx\n", (unsigned long)optr);
    print("  RDP 0x%02lx (0xAA = level 0)\n",
          (unsigned long)(optr & 0xFFu));
    print("  nBOOT1 %lu, nSWBOOT0 %lu, nBOOT0 %lu\n",
          (unsigned long)((optr >> 23) & 1u),
          (unsigned long)((optr >> 26) & 1u),
          (unsigned long)((optr >> 27) & 1u));
    print("  IWDG_SW %lu (1 = started by software)\n",
          (unsigned long)((optr >> 16) & 1u));

    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    uint32_t mode = SYSCFG->MEMRMP & 7u;    /* RM0440 §10.2.1 */
    print("at address 0: %s (MEM_MODE %lu)\n",
          mode < 5 ? boot_names[mode] : "?", (unsigned long)mode);
    /* GCC treats address 0 as a null pointer and refuses to read it;
     * the empty asm hides the value from the optimizer. */
    uintptr_t at0 = 0;
    __asm volatile ("" : "+r"(at0));
    const uint32_t *zero = (const uint32_t *)at0;
    const uint32_t *main_flash = (const uint32_t *)0x08000000u;
    print("words at 0x00000000: %08lx %08lx\n",
          (unsigned long)zero[0], (unsigned long)zero[1]);
    print("words at 0x08000000: %08lx %08lx\n",
          (unsigned long)main_flash[0], (unsigned long)main_flash[1]);
    print("ROM bootloader ID at 0x1FFF6FFE: 0x%02x\n",
          *(const uint8_t *)0x1FFF6FFEu);
    print("done\n");
    for (;;) {
    }
}
