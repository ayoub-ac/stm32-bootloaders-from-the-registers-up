/* flashtest - erase, program and break the rules on purpose, on the
 * last page of flash (page 63, 0x0801F800), timed with the cycle
 * counter at 170 MHz. */
#include "stm32g4xx.h"
#include "clock.h"
#include "cycles.h"
#include "flash.h"
#include "print.h"
#include "uart.h"

#define PAGE  63u
#define ADDR  (FLASH_BASE + PAGE * 0x800u)

static const char *flags(uint32_t sr)
{
    static char buf[64];
    static const struct { uint32_t bit; const char *name; } f[] = {
        { FLASH_SR_PROGERR, "PROGERR " },
        { FLASH_SR_WRPERR, "WRPERR " },
        { FLASH_SR_PGAERR, "PGAERR " },
        { FLASH_SR_SIZERR, "SIZERR " },
        { FLASH_SR_PGSERR, "PGSERR " }, { FLASH_SR_OPERR, "OPERR " },
    };
    char *p = buf;
    *p = 0;
    for (unsigned i = 0; i < sizeof f / sizeof f[0]; i++)
        if (sr & f[i].bit)
            for (const char *s = f[i].name; *s; )
                *p++ = *s++;
    if (p > buf)
        p--;                        /* drop the last space */
    *p = 0;
    return sr ? buf : "none";
}

static uint32_t us(uint32_t cycles)
{
    return cycles / (SYSCLK_HZ / 1000000u);
}

/* Runs from RAM (section .ramfunc, copied with .data): it can poll
 * FLASH_SR while the flash is busy. The same loop in flash stalls. */
__attribute__((section(".ramfunc"), noinline))
static uint32_t erase_counting_in_ram(uint32_t page)
{
    uint32_t n = 0;
    FLASH->CR = (FLASH->CR & ~FLASH_CR_PNB) | FLASH_CR_PER
              | (page << FLASH_CR_PNB_Pos);
    FLASH->CR |= FLASH_CR_STRT;
    while (FLASH->SR & FLASH_SR_BSY)
        n++;
    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB);
    return n;
}

__attribute__((noinline))
static uint32_t erase_counting_in_flash(uint32_t page)
{
    uint32_t n = 0;
    FLASH->CR = (FLASH->CR & ~FLASH_CR_PNB) | FLASH_CR_PER
              | (page << FLASH_CR_PNB_Pos);
    FLASH->CR |= FLASH_CR_STRT;
    while (FLASH->SR & FLASH_SR_BSY)
        n++;
    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB);
    return n;
}

static void unlock(void)
{
    FLASH->KEYR = 0x45670123u;
    FLASH->KEYR = 0xCDEF89ABu;
}

int main(void)
{
    clock_init();
    uart_init(APB1_HZ);
    cycles_init();
    print("\nflashtest on page %u at 0x%08lx\n", PAGE,
          (unsigned long)ADDR);

    /* 1. Erase: every bit to 1. */
    uint32_t t0 = cycles_now();
    uint32_t err = flash_erase_page(PAGE);
    uint32_t t1 = cycles_now();
    const uint32_t *w = (const uint32_t *)ADDR;
    unsigned ff = 0;
    for (unsigned i = 0; i < 512; i++)
        ff += w[i] == 0xFFFFFFFFu;
    print("erase: %lu us, errors %s, %u of 512 words 0xFFFFFFFF\n",
          (unsigned long)us(t1 - t0), flags(err), ff);

    /* 2. Program the whole page, one double word at a time. */
    uint32_t worst = 0;
    t0 = cycles_now();
    for (unsigned i = 0; i < 256; i++) {
        uint32_t a = cycles_now();
        err |= flash_program_dword(ADDR + 8 * i, i, ~i);
        uint32_t d = cycles_now() - a;
        if (d > worst)
            worst = d;
    }
    t1 = cycles_now();
    unsigned ok = 0;
    for (unsigned i = 0; i < 256; i++)
        ok += w[2 * i] == i && w[2 * i + 1] == ~i;
    print("program 256 double words: %lu us, %lu us each, "
          "worst %lu us\n", (unsigned long)us(t1 - t0),
          (unsigned long)us((t1 - t0) / 256),
          (unsigned long)us(worst));
    print("  errors %s, %u of 256 read back\n", flags(err), ok);

    /* 3. The rules, broken one at a time. */
    err = flash_program_dword(ADDR + 16, 0x12345678u, 0x9ABCDEF0u);
    print("program over data: %s, words still 0x%08lx 0x%08lx\n",
          flags(err), (unsigned long)w[4], (unsigned long)w[5]);
    err = flash_program_dword(ADDR + 8, 0, 0);
    print("program zeros over data: %s, words now 0x%08lx 0x%08lx\n",
          flags(err), (unsigned long)w[2], (unsigned long)w[3]);
    err = flash_program_dword(ADDR + 4, 0, 0);
    print("program at addr + 4: %s\n", flags(err));

    unlock();
    FLASH->CR |= FLASH_CR_PG;
    *(volatile uint8_t *)(ADDR + 2048 - 8) = 0x55;     /* one byte */
    while (FLASH->SR & FLASH_SR_BSY) {
    }
    uint32_t sr = FLASH->SR;
    FLASH->SR = sr;
    FLASH->CR &= ~FLASH_CR_PG;
    FLASH->CR |= FLASH_CR_LOCK;
    print("byte write: %s\n", flags(sr));

    /* 4. EOP is set only when EOPIE is (RM0440 Table 36): program
     * two double words of a fresh page. */
    flash_erase_page(PAGE);
    for (unsigned eopie = 0; eopie < 2; eopie++) {
        unlock();
        if (eopie)
            FLASH->CR |= FLASH_CR_EOPIE;    /* NVIC line stays off */
        FLASH->CR |= FLASH_CR_PG;
        *(volatile uint32_t *)(ADDR + 8 * eopie) = 1;
        *(volatile uint32_t *)(ADDR + 8 * eopie + 4) = 2;
        while (FLASH->SR & FLASH_SR_BSY) {
        }
        sr = FLASH->SR;
        FLASH->SR = sr;
        FLASH->CR &= ~(FLASH_CR_PG | FLASH_CR_EOPIE);
        FLASH->CR |= FLASH_CR_LOCK;
        print("program with EOPIE = %u: EOP = %lu\n", eopie,
              (unsigned long)(sr & FLASH_SR_EOP));
    }

    /* 5. Who keeps running during an erase? */
    unlock();
    uint32_t in_ram = erase_counting_in_ram(PAGE);
    uint32_t in_flash = erase_counting_in_flash(PAGE);
    FLASH->CR |= FLASH_CR_LOCK;
    print("BSY polls during one erase: from RAM %lu, "
          "from flash %lu\n",
          (unsigned long)in_ram, (unsigned long)in_flash);
    print("done\n");
    for (;;) {
    }
}
