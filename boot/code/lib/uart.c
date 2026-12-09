/*
 * uart.c - polled USART2 console (RM0440 §40). On the NUCLEO-G431RB,
 * PA2 and PA3 reach the ST-LINK's virtual COM port (UM2505 §7.6.5).
 */
#include "stm32g4xx.h"
#include "uart.h"

#define BAUD 115200u

void uart_init(uint32_t pclk_hz)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;
    /* Start from the reset state, whatever ran before (the ROM's Go
     * command leaves USART2 running at 8E1, Chapter 2). */
    RCC->APB1RSTR1 |= RCC_APB1RSTR1_USART2RST;
    RCC->APB1RSTR1 &= ~RCC_APB1RSTR1_USART2RST;
    (void)RCC->APB1ENR1;

    /* PA2, PA3: alternate function 7, USART2 (DS12589 Table 13). */
    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~(0xFFu << 8)) | (0x77u << 8);
    /* A pull-up on PA3 (RX) keeps an unconnected line idle-high. */
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3u << 6)) | (1u << 6);
    GPIOA->MODER = (GPIOA->MODER & ~(0xFu << 4)) | (0xAu << 4);

    /* Oversampling by 16: BRR = clock / baud, rounded (RM0440
     * §40.5.7). 16 MHz gives 139: 115108 baud, 0.08 % slow. */
    USART2->BRR = (pclk_hz + BAUD / 2) / BAUD;
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE;
    USART2->CR1 |= USART_CR1_UE;
}

void uart_putc(char c)
{
    while (!(USART2->ISR & USART_ISR_TXE)) {
    }
    USART2->TDR = (uint8_t)c;
}

void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

void uart_write(const void *buf, uint32_t n)
{
    const uint8_t *p = buf;
    while (n--)
        uart_putc((char)*p++);
}

int uart_getc_nonblock(void)
{
    if (USART2->ISR & USART_ISR_ORE)
        USART2->ICR = USART_ICR_ORECF;  /* while set, data is lost */
    if (!(USART2->ISR & USART_ISR_RXNE))
        return -1;
    return (int)(USART2->RDR & 0xFFu);
}

void uart_flush(void)
{
    while (!(USART2->ISR & USART_ISR_TC)) {
    }
}

void uart_deinit(void)
{
    uart_flush();
    RCC->APB1RSTR1 |= RCC_APB1RSTR1_USART2RST;
    RCC->APB1RSTR1 &= ~RCC_APB1RSTR1_USART2RST;
    RCC->AHB2RSTR |= RCC_AHB2RSTR_GPIOARST;
    RCC->AHB2RSTR &= ~RCC_AHB2RSTR_GPIOARST;
    RCC->APB1ENR1 &= ~RCC_APB1ENR1_USART2EN;
    RCC->AHB2ENR &= ~RCC_AHB2ENR_GPIOAEN;
}
