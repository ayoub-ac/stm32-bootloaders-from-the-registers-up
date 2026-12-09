#ifndef UART_H
#define UART_H
#include <stdint.h>

/* USART2 on PA2/PA3, the ST-LINK virtual COM port: 115200 8N1.
 * pclk_hz is the APB1 clock USART2 runs from. */
void uart_init(uint32_t pclk_hz);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_write(const void *buf, uint32_t n);   /* raw bytes */
int  uart_getc_nonblock(void);  /* -1 when nothing has arrived */
void uart_flush(void);          /* until the last stop bit is out */
void uart_deinit(void);         /* USART2 and GPIOA back to reset */
#endif
