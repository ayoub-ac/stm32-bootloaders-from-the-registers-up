#ifndef CRC_H
#define CRC_H
#include <stdint.h>

/* CRC-32 as zlib, Ethernet and PNG compute it: polynomial 0x04C11DB7,
 * reflected, initial value and final XOR 0xFFFFFFFF.
 * crc32("123456789") = 0xCBF43926. */
uint32_t crc32_hw(const void *data, uint32_t n);    /* CRC unit */
uint32_t crc32_sw(const void *data, uint32_t n);    /* bit by bit */
#endif
