/*
 * clock.c - bring the STM32G431 from the 16 MHz HSI16 it resets on
 * to 170 MHz through the main PLL (RM0440 §7.2, §7.4).
 *   PLL: 16 MHz / M 4 = 4 MHz in, x N 85 = 340 MHz VCO,
 *        / R 2 = 170 MHz SYSCLK.
 *   AHB, APB1 and APB2 / 1: every bus and timer at 170 MHz.
 */
#include "stm32g4xx.h"
#include "clock.h"

void clock_init(void)
{
    /* Range 1 boost mode for 170 MHz (RM0440 §6.1.5): halve HCLK
     * first, clear R1MODE, set 4 flash wait states (RM0440 §5.3.3,
     * Table 29), switch to the PLL, then after at least 1 us set
     * HCLK = SYSCLK (RM0440 §7.2.7). */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_HPRE) | RCC_CFGR_HPRE_DIV2;
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    (void)RCC->APB1ENR1;
    PWR->CR5 &= ~PWR_CR5_R1MODE;            /* 0: range 1 boost */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_LATENCY_4WS | FLASH_ACR_PRFTEN
               | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    while ((FLASH->ACR & FLASH_ACR_LATENCY)
           != FLASH_ACR_LATENCY_4WS) {
    }

    /* The PLLM field holds M - 1; PLLR = 0 means / 2. */
    RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_HSI
                 | ((4u - 1u) << RCC_PLLCFGR_PLLM_Pos)
                 | (85u << RCC_PLLCFGR_PLLN_Pos)
                 | (0u << RCC_PLLCFGR_PLLR_Pos)
                 | RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
    }

    RCC->CFGR = RCC_CFGR_HPRE_DIV2 | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }
    for (volatile uint32_t i = 0; i < 100; i++) {   /* > 1 us */
    }
    RCC->CFGR = RCC_CFGR_HPRE_DIV1 | RCC_CFGR_SW_PLL;
}

uint32_t clock_sysclk_hz(void)
{
    uint32_t sws = (RCC->CFGR & RCC_CFGR_SWS) >> RCC_CFGR_SWS_Pos;
    if (sws != 3u)                      /* 1: HSI16 (RM0440 §7.4.3) */
        return 16000000u;
    uint32_t cfg = RCC->PLLCFGR;        /* PLL from HSI16 assumed */
    uint32_t m = ((cfg & RCC_PLLCFGR_PLLM) >> RCC_PLLCFGR_PLLM_Pos)
               + 1u;
    uint32_t n = (cfg & RCC_PLLCFGR_PLLN) >> RCC_PLLCFGR_PLLN_Pos;
    uint32_t r = ((cfg & RCC_PLLCFGR_PLLR) >> RCC_PLLCFGR_PLLR_Pos)
               * 2u + 2u;
    return 16000000u / m * n / r;
}
