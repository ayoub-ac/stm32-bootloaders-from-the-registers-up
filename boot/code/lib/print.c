/*
 * print.c - format into a buffer, then send the buffer in one piece.
 * Nothing here is shared between callers except the UART itself,
 * which is why Chapter 8 adds a mutex around print().
 */
#include <stdarg.h>
#include <stdint.h>
#include "print.h"
#include "uart.h"

static size_t put_num(char *buf, size_t pos, size_t size,
                      unsigned long v, unsigned base, int neg,
                      int width, char pad)
{
    char tmp[12];
    int n = 0;
    do {
        tmp[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    if (neg)
        tmp[n++] = '-';
    while (width-- > n && pos + 1 < size)
        buf[pos++] = pad;
    while (n && pos + 1 < size)
        buf[pos++] = tmp[--n];
    return pos;
}

int format(char *buf, size_t size, const char *fmt, va_list ap)
{
    size_t pos = 0;
    for (; *fmt && pos + 1 < size; fmt++) {
        if (*fmt != '%') {
            buf[pos++] = *fmt;
            continue;
        }
        char pad = ' ';
        int width = 0, is_long = 0, left = 0;
        if (*++fmt == '-') {
            left = 1;
            fmt++;
        }
        if (*fmt == '0')
            pad = *fmt++;
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + (*fmt++ - '0');
        if (*fmt == 'l') {
            is_long = 1;
            fmt++;
        }
        switch (*fmt) {
        case 's': {
            const char *s = va_arg(ap, const char *);
            int len = 0;
            while (s[len])
                len++;
            while (!left && width-- > len && pos + 1 < size)
                buf[pos++] = ' ';
            while (*s && pos + 1 < size)
                buf[pos++] = *s++;
            while (left && width-- > len && pos + 1 < size)
                buf[pos++] = ' ';
            break;
        }
        case 'c':
            buf[pos++] = (char)va_arg(ap, int);
            break;
        case 'd': {
            long v = is_long ? va_arg(ap, long) : va_arg(ap, int);
            unsigned long u = v < 0 ? 0ul - (unsigned long)v
                                    : (unsigned long)v;
            pos = put_num(buf, pos, size, u, 10, v < 0, width, pad);
            break;
        }
        case 'u':
        case 'x': {
            unsigned long v = is_long ? va_arg(ap, unsigned long)
                                      : va_arg(ap, unsigned);
            pos = put_num(buf, pos, size, v, *fmt == 'x' ? 16 : 10,
                          0, width, pad);
            break;
        }
        case '%':
            buf[pos++] = '%';
            break;
        default:            /* unknown: print it as it is */
            buf[pos++] = '%';
            if (*fmt && pos + 1 < size)
                buf[pos++] = *fmt;
            break;
        }
        if (!*fmt)
            break;
    }
    buf[pos] = '\0';
    return (int)pos;
}

void print(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    format(buf, sizeof buf, fmt, ap);
    va_end(ap);
    uart_puts(buf);
}
