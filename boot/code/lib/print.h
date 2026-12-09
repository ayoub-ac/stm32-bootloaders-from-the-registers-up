/* print.h - a small printf for the console (Chapter 2). Formats:
 * %s %c %d %u %x %lu %ld %lx %%, with an optional width, the 0 flag
 * for numbers and the - flag for strings: "%5u", "%08lx", "%-8s". */
#ifndef PRINT_H
#define PRINT_H

#include <stdarg.h>
#include <stddef.h>

void print(const char *fmt, ...)
    __attribute__((format(printf, 1, 2)));
int  format(char *buf, size_t size, const char *fmt, va_list ap);

#endif
