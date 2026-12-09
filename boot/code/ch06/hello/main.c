/* hello - a well-behaved application: it says which slot and version
 * it is, confirms itself in the boot log, then blinks LD2 (PA5) and
 * reports once a second, kicking the watchdog as it goes. */
#include "stm32g4xx.h"
#include "app.h"
#include "clock.h"
#include "iwdg.h"
#include "print.h"

static volatile uint32_t ms;

void SysTick_Handler(void)
{
    ms++;
}

int main(void)
{
    app_init();
    print("\nhello: version %lu in slot %c\n",
          (unsigned long)app_version(), 'A' + app_slot());
    int c = app_confirm();
    print("hello: %s\n", c > 0 ? "confirmed" :
          c == 0 ? "nothing to confirm" : "confirm failed");

    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    GPIOA->MODER = (GPIOA->MODER & ~(3u << 10)) | (1u << 10);
    SysTick_Config(SYSCLK_HZ / 1000u);      /* 1 ms ticks */

    for (uint32_t n = 1, next = 1000;; ) {
        iwdg_kick();
        if (ms >= next) {
            GPIOA->ODR ^= 1u << 5;
            print("hello: alive %lu\n", (unsigned long)n++);
            next += 1000;
        }
    }
}
