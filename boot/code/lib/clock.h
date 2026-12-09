/* clock.h - 170 MHz from HSI16 and the PLL (Chapter 2). */
#ifndef CLOCK_H
#define CLOCK_H
#include <stdint.h>

#define SYSCLK_HZ 170000000u    /* core, AHB, SysTick */
#define APB1_HZ   170000000u    /* USART2, LPUART1, I2C, TIM2-7 */
#define APB2_HZ   170000000u    /* USART1, SYSCFG, TIM1, TIM15-17 */
#define TIMCLK_HZ 170000000u    /* all timers: APB prescalers are 1 */

void clock_init(void);
/* SYSCLK as RCC is set now: HSI16, or the PLL fed by HSI16. */
uint32_t clock_sysclk_hz(void);

#endif
