/*
 * flash.c - erase and program the STM32G431's single-bank main flash:
 * 64 pages of 2 KB, programmed one 64-bit double word at a time
 * (RM0440 §5.3.1, §5.3.7). Code may run from the same flash: while a
 * page erases or a double word programs, every fetch from flash
 * waits on the bus until the operation ends (RM0440 §5.3.5).
 */
#include "stm32g4xx.h"
#include "flash.h"

#define KEY1 0x45670123u            /* RM0440 §5.3.5, unlocking */
#define KEY2 0xCDEF89ABu
#define ERRORS (FLASH_SR_OPERR | FLASH_SR_PROGERR | FLASH_SR_WRPERR \
                | FLASH_SR_PGAERR | FLASH_SR_SIZERR \
                | FLASH_SR_PGSERR | FLASH_SR_MISERR \
                | FLASH_SR_FASTERR)

static void unlock(void)
{
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR = KEY1;
        FLASH->KEYR = KEY2;
    }
}

static void lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

/* Wait for BSY to clear, then return and clear the error flags. */
static uint32_t wait(void)
{
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    uint32_t err = FLASH->SR & ERRORS;
    FLASH->SR = err | FLASH_SR_EOP;     /* write 1 to clear */
    return err;
}

uint32_t flash_page_of(uint32_t addr)
{
    return (addr - FLASH_BASE) / 0x800u;
}

uint32_t flash_erase_page(uint32_t page)
{
    unlock();
    uint32_t err = wait();          /* flags left by earlier work */
    (void)err;
    FLASH->CR = (FLASH->CR & ~FLASH_CR_PNB)
              | FLASH_CR_PER | (page << FLASH_CR_PNB_Pos);
    FLASH->CR |= FLASH_CR_STRT;
    err = wait();
    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB);
    /* The caches may hold words of the old page (RM0440 §5.3.7):
     * reset them, which is allowed only while they are off. */
    uint32_t acr = FLASH->ACR;
    FLASH->ACR = acr & ~(FLASH_ACR_ICEN | FLASH_ACR_DCEN);
    FLASH->ACR |= FLASH_ACR_ICRST | FLASH_ACR_DCRST;
    FLASH->ACR &= ~(FLASH_ACR_ICRST | FLASH_ACR_DCRST);
    FLASH->ACR = acr;
    lock();
    return err;
}

uint32_t flash_program_dword(uint32_t addr, uint32_t lo, uint32_t hi)
{
    unlock();
    (void)wait();
    FLASH->CR |= FLASH_CR_PG;
    /* Two word writes to one aligned double word start the
     * programming; the first must be the lower address. */
    *(volatile uint32_t *)addr = lo;
    __ISB();
    *(volatile uint32_t *)(addr + 4) = hi;
    uint32_t err = wait();
    FLASH->CR &= ~FLASH_CR_PG;
    lock();
    return err;
}

uint32_t flash_program(uint32_t addr, const void *data, uint32_t n)
{
    const uint8_t *p = data;
    for (uint32_t i = 0; i < n; i += 8) {
        uint32_t lo, hi;
        __builtin_memcpy(&lo, p + i, 4);    /* may be unaligned */
        __builtin_memcpy(&hi, p + i + 4, 4);
        uint32_t err = flash_program_dword(addr + i, lo, hi);
        if (err)
            return err;
    }
    return 0;
}
