/*
 * bootlog.c - the boot state as an append-only log in flash.
 *
 * A record is one double word, programmed in one operation (RM0440
 * §5.3.7). The first word holds a marker, the type, the slot and a
 * check byte; the second the value. Reading never needs to trust a
 * record: an erased one ends the log, one that fails its check is
 * skipped. Each page starts with a PAGE record carrying a sequence
 * number; the valid page with the highest number is the log. When it
 * fills, the state is written to the other page first and that
 * page's PAGE record last, so a reset at any moment leaves one
 * complete log (Chapter 7).
 */
#include "stm32g4xx.h"
#include "bootlog.h"
#include "flash.h"
#include "layout.h"

#define MARK       0xB1u
#define PER_PAGE   (MAP_PAGE_SIZE / 8u)
#define ERASED     0xFFFFFFFFu

/* Set by the NMI handler when reading a record hit a double ECC
 * error (RM0440 §5.3.2), a record half-written when power failed. */
static volatile uint32_t ecc_error;

void NMI_Handler(void)
{
    if (FLASH->ECCR & FLASH_ECCR_ECCD) {
        FLASH->ECCR |= FLASH_ECCR_ECCD;     /* write 1 to clear */
        ecc_error = 1;
        return;
    }
    for (;;) {                              /* some other NMI */
    }
}

uint32_t slot_addr(int slot)
{
    return slot == 0 ? MAP_SLOT_A : MAP_SLOT_B;
}

static uint32_t page_addr(int page)
{
    return MAP_LOG_ADDR + (uint32_t)page * MAP_PAGE_SIZE;
}

static uint8_t check_byte(uint32_t type, uint32_t slot,
                          uint32_t value)
{
    uint32_t sum = MARK + type + slot + (value & 0xFFu)
                 + ((value >> 8) & 0xFFu) + ((value >> 16) & 0xFFu)
                 + (value >> 24);
    return (uint8_t)~sum;
}

static uint32_t tag(uint32_t type, uint32_t slot, uint32_t value)
{
    return MARK << 24 | type << 16 | slot << 8
         | check_byte(type, slot, value);
}

/* Read one record: 1 valid, 0 erased (end of log), -1 unreadable. */
static int get(uint32_t addr, uint32_t *type, uint32_t *slot,
               uint32_t *value)
{
    ecc_error = 0;
    uint32_t t = ((volatile const uint32_t *)addr)[0];
    uint32_t v = ((volatile const uint32_t *)addr)[1];
    if (ecc_error)
        return -1;
    if (t == ERASED && v == ERASED)
        return 0;
    *type = (t >> 16) & 0xFFu;
    *slot = (t >> 8) & 0xFFu;
    *value = v;
    if (t >> 24 != MARK || *slot > 1u || *type < LOG_PAGE
        || *type > LOG_REJECT
        || (t & 0xFFu) != check_byte(*type, *slot, v))
        return -1;
    return 1;
}

static void apply(struct boot_state *s, uint32_t type, int slot,
                  uint32_t value)
{
    switch (type) {
    case LOG_INSTALL:
        if (s->active == slot)
            s->active = LOG_NONE;
        s->pending = slot;
        s->pending_version = value;
        s->attempts = 0;
        break;
    case LOG_ATTEMPT:
        if (s->pending == slot)
            s->attempts = value;
        break;
    case LOG_CONFIRM:
        s->active = slot;
        s->active_version = value;
        if (s->pending == slot)
            s->pending = LOG_NONE;
        break;
    case LOG_REJECT:
        if (s->pending == slot)
            s->pending = LOG_NONE;
        break;
    }
}

void log_read(struct boot_state *s)
{
    s->active = s->pending = s->page = LOG_NONE;
    s->active_version = s->pending_version = s->attempts = 0;
    s->seq = 0;
    s->next = 0;
    s->records = s->bad = 0;

    /* The log is the page whose first record is a valid PAGE record
     * with the higher sequence number. */
    for (int p = 0; p < MAP_LOG_PAGES; p++) {
        uint32_t type, slot, value;
        if (get(page_addr(p), &type, &slot, &value) == 1
            && type == LOG_PAGE
            && (s->page == LOG_NONE || value > s->seq)) {
            s->page = p;
            s->seq = value;
        }
    }
    if (s->page == LOG_NONE)
        return;

    uint32_t base = page_addr(s->page), i;
    for (i = 1; i < PER_PAGE; i++) {
        uint32_t type, slot, value;
        int r = get(base + 8u * i, &type, &slot, &value);
        if (r == 0)
            break;
        if (r < 0 || type == LOG_PAGE) {
            s->bad++;
            continue;
        }
        s->records++;
        apply(s, type, (int)slot, value);
    }
    s->next = i;
}

static uint32_t put(uint32_t addr, uint32_t type, uint32_t slot,
                    uint32_t value)
{
    return flash_program_dword(addr, tag(type, slot, value), value);
}

/* Start a new page holding only the current state; its PAGE record
 * goes in last. */
static uint32_t compact(struct boot_state *s)
{
    int to = s->page == LOG_NONE ? 0 : 1 - s->page;
    uint32_t base = page_addr(to), i = 1, err;

    err = flash_erase_page(flash_page_of(base));
    if (!err && s->active != LOG_NONE)
        err = put(base + 8u * i++, LOG_CONFIRM, (uint32_t)s->active,
                  s->active_version);
    if (!err && s->pending != LOG_NONE) {
        err = put(base + 8u * i++, LOG_INSTALL, (uint32_t)s->pending,
                  s->pending_version);
        if (!err && s->attempts)
            err = put(base + 8u * i++, LOG_ATTEMPT,
                      (uint32_t)s->pending, s->attempts);
    }
    if (!err)
        err = put(base, LOG_PAGE, 0, s->seq + 1u);
    if (err)
        return err;
    s->page = to;
    s->seq++;
    s->next = i;
    s->records = i - 1u;
    s->bad = 0;
    return 0;
}

uint32_t log_append(struct boot_state *s, enum log_type type,
                    int slot, uint32_t value)
{
    if (s->page == LOG_NONE || s->next >= PER_PAGE) {
        uint32_t err = compact(s);
        if (err)
            return err;
    }
    uint32_t err = put(page_addr(s->page) + 8u * s->next, type,
                       (uint32_t)slot, value);
    s->next++;              /* a failed record is skipped when read */
    if (err)
        return err;
    s->records++;
    apply(s, type, slot, value);
    return 0;
}
