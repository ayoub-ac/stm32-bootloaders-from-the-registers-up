#ifndef FLASH_H
#define FLASH_H
#include <stdint.h>

/* Erase and program the main flash (RM0440 §5.3.5 to §5.3.7). Each
 * call returns 0, or the FLASH_SR error bits that stopped it. */
uint32_t flash_erase_page(uint32_t page);              /* 0 to 63 */
uint32_t flash_program(uint32_t addr, const void *data, uint32_t n);
                                       /* addr and n multiples of 8 */
uint32_t flash_program_dword(uint32_t addr, uint32_t lo, uint32_t hi);
uint32_t flash_page_of(uint32_t addr);
#endif
