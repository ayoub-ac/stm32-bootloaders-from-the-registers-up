/*
 * crc.c - CRC-32 on the CRC unit (RM0440 §16) and in plain C.
 *
 * The unit shifts each word in most significant bit first; zlib's
 * CRC-32 takes each byte least significant bit first. Reversing the
 * input bits of a whole word (REV_IN = 11) feeds a little-endian
 * word's first byte first, bit 0 first; REV_OUT reverses the result
 * back (RM0440 §16.3.3). The final XOR is left to software.
 */
#include "stm32g4xx.h"
#include "crc.h"

uint32_t crc32_hw(const void *data, uint32_t n)
{
    const uint8_t *p = data;
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    (void)RCC->AHB1ENR;
    CRC->POL = 0x04C11DB7u;                 /* the reset value */
    CRC->INIT = 0xFFFFFFFFu;
    CRC->CR = CRC_CR_REV_OUT | (3u << CRC_CR_REV_IN_Pos)
            | CRC_CR_RESET;
    for (; n >= 4; n -= 4, p += 4) {
        uint32_t w;
        __builtin_memcpy(&w, p, 4);
        CRC->DR = w;
    }
    /* Leftover bytes: 8-bit writes, each byte's bits reversed. */
    CRC->CR = CRC_CR_REV_OUT | (1u << CRC_CR_REV_IN_Pos);
    for (; n; n--)
        *(volatile uint8_t *)&CRC->DR = *p++;
    return CRC->DR ^ 0xFFFFFFFFu;
}

uint32_t crc32_sw(const void *data, uint32_t n)
{
    const uint8_t *p = data;
    uint32_t crc = 0xFFFFFFFFu;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)         /* 0xEDB88320: the
                                               polynomial reversed */
            crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1u));
    }
    return crc ^ 0xFFFFFFFFu;
}
