#ifndef JUMP_H
#define JUMP_H
#include <stdint.h>

/* Start the program whose vector table is at vectors, as a reset
 * would. The caller has put back every peripheral it used. */
__attribute__((noreturn)) void jump_to(uint32_t vectors);
#endif
