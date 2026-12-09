/*
 * boot - the book's bootloader (Chapters 6 to 9). Runs at the 16 MHz
 * the chip resets with and uses no interrupts.
 *
 * After a reset it listens on the console for 300 ms. A frame from
 * tools/blflash.py keeps it in update mode, where it writes a new
 * image into the slot that is not running. Otherwise it reads the
 * boot log and starts a program: a new image on trial, up to three
 * times, or the last confirmed one.
 */
#include "stm32g4xx.h"
#include "bootlog.h"
#include "crc.h"
#include "flash.h"
#include "image.h"
#include "iwdg.h"
#include "jump.h"
#include "layout.h"
#include "print.h"
#include "uart.h"

#define HZ          16000000u
#define WINDOW_MS   300u
#define FOREVER     0xFFFFFFFFu
#define SOF         0xB1u       /* first byte of every frame */
#define MAX_DATA    256u

enum { CMD_INFO = 1, CMD_ERASE, CMD_WRITE, CMD_CHECK, CMD_BOOT };
enum { ST_OK, ST_BAD_FRAME, ST_BAD_CMD, ST_BAD_ARG, ST_FLASH_ERROR,
       ST_BAD_IMAGE };

static struct boot_state st;

/* ---- time from the cycle counter: no interrupts needed ---- */

static void ticks_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* A byte, or -1 after ms milliseconds (FOREVER: wait for one). */
static int getc_within(uint32_t ms)
{
    uint32_t t0 = DWT->CYCCNT;
    for (;;) {
        int c = uart_getc_nonblock();
        if (c >= 0)
            return c;
        if (ms != FOREVER && (DWT->CYCCNT - t0) / (HZ / 1000u) >= ms)
            return -1;
    }
}

/* ---- frames: SOF, type, length (LE), data, CRC-32 (LE) ---- */

static uint8_t buf[3 + 4 + MAX_DATA + 4];

static uint32_t get_le(const uint8_t *p, unsigned n)
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | p[n];
    return v;
}

static void put_le(uint8_t *p, uint32_t v, unsigned n)
{
    while (n--) {
        *p++ = (uint8_t)v;
        v >>= 8;
    }
}

/* Wait up to first_ms for a SOF, then read the rest of the frame
 * with at most 100 ms between bytes. Returns the data length, -1
 * for silence, -2 for a broken frame. */
static int receive(uint32_t first_ms)
{
    int c;
    do {
        if ((c = getc_within(first_ms)) < 0)
            return -1;
    } while (c != SOF);
    for (unsigned i = 0; i < 3; i++) {
        if ((c = getc_within(100)) < 0)
            return -2;
        buf[i] = (uint8_t)c;
    }
    uint32_t len = get_le(buf + 1, 2);
    if (len > 4u + MAX_DATA)
        return -2;
    for (unsigned i = 0; i < len + 4u; i++) {
        if ((c = getc_within(100)) < 0)
            return -2;
        buf[3 + i] = (uint8_t)c;
    }
    if (crc32_hw(buf, 3 + len) != get_le(buf + 3 + len, 4))
        return -2;
    return (int)len;
}

static void reply(uint8_t status, const uint8_t *data, unsigned len)
{
    uint8_t out[3 + 32 + 4];
    out[0] = status;
    put_le(out + 1, len, 2);
    for (unsigned i = 0; i < len; i++)
        out[3 + i] = data[i];
    put_le(out + 3 + len, crc32_hw(out, 3 + len), 4);
    uart_putc((char)SOF);
    uart_write(out, 3 + len + 4);
}

static void reply_flash_error(uint32_t err)
{
    uint8_t d[4];
    put_le(d, err, 4);
    reply(ST_FLASH_ERROR, d, 4);
}

/* ---- update mode ---- */

/* The slot an update goes to: never the one running. */
static int target_slot(void)
{
    return st.active == 0 ? 1 : 0;
}

static void cmd_info(void)
{
    uint8_t d[20];
    d[0] = 1;                               /* protocol version */
    d[1] = (uint8_t)st.active;              /* 0xFF: none */
    d[2] = (uint8_t)st.pending;
    d[3] = (uint8_t)target_slot();
    put_le(d + 4, st.active_version, 4);
    put_le(d + 8, st.pending_version, 4);
    put_le(d + 12, st.attempts, 4);
    put_le(d + 16, MAP_SLOT_SIZE, 4);
    reply(ST_OK, d, sizeof d);
}

static void cmd_erase(uint32_t len)
{
    uint32_t size = len == 4 ? get_le(buf + 3, 4) : 0;
    if (size == 0 || size > MAP_SLOT_SIZE) {
        reply(ST_BAD_ARG, 0, 0);
        return;
    }
    uint32_t first = flash_page_of(slot_addr(target_slot()));
    uint32_t pages = (size + MAP_PAGE_SIZE - 1u) / MAP_PAGE_SIZE;
    for (uint32_t p = 0; p < pages; p++) {
        uint32_t err = flash_erase_page(first + p);
        if (err) {
            reply_flash_error(err);
            return;
        }
    }
    reply(ST_OK, 0, 0);
}

static void cmd_write(uint32_t len)
{
    uint32_t off = get_le(buf + 3, 4), n = len - 4u;
    if (len < 4u + 8u || n % 8u || off % 8u
        || off + n > MAP_SLOT_SIZE) {
        reply(ST_BAD_ARG, 0, 0);
        return;
    }
    uint32_t err = flash_program(slot_addr(target_slot()) + off,
                                 buf + 7, n);
    if (err) {
        reply_flash_error(err);
        return;
    }
    reply(ST_OK, 0, 0);
}

static void cmd_check(void)
{
    int slot = target_slot();
    enum image_result r = image_check(slot_addr(slot));
    if (r != IMAGE_OK) {
        uint8_t d = (uint8_t)r;
        reply(ST_BAD_IMAGE, &d, 1);
        return;
    }
    uint32_t version = image_header_at(slot_addr(slot))->version;
    uint32_t err = log_append(&st, LOG_INSTALL, slot, version);
    if (err) {
        reply_flash_error(err);
        return;
    }
    uint8_t d[4];
    put_le(d, version, 4);
    reply(ST_OK, d, 4);
}

/* Serve frames, starting with one already received, until BOOT. */
static void update_mode(int len)
{
    for (;;) {
        if (len == -2) {
            reply(ST_BAD_FRAME, 0, 0);
        } else if (len >= 0) {
            switch (buf[0]) {
            case CMD_INFO:  cmd_info(); break;
            case CMD_ERASE: cmd_erase((uint32_t)len); break;
            case CMD_WRITE: cmd_write((uint32_t)len); break;
            case CMD_CHECK: cmd_check(); break;
            case CMD_BOOT:  reply(ST_OK, 0, 0); return;
            default:        reply(ST_BAD_CMD, 0, 0); break;
            }
        }
        len = receive(FOREVER);
    }
}

/* ---- choosing a program ---- */

static void start(int slot, const char *how)
{
    const struct image_header *h = image_header_at(slot_addr(slot));
    print("boot: starting slot %c, version %lu, %s\n", 'A' + slot,
          (unsigned long)h->version, how);
    uart_deinit();
    RCC->AHB1RSTR |= RCC_AHB1RSTR_CRCRST;
    RCC->AHB1RSTR &= ~RCC_AHB1RSTR_CRCRST;
    RCC->AHB1ENR &= ~RCC_AHB1ENR_CRCEN;
    iwdg_start();                       /* the application kicks it */
    jump_to(slot_addr(slot) + MAP_HEADER_SIZE);
}

static void show_state(void)
{
    print("boot: log page %d, sequence %lu, %lu records, %lu bad\n",
          st.page, (unsigned long)st.seq, (unsigned long)st.records,
          (unsigned long)st.bad);
    if (st.active != LOG_NONE)
        print("boot: active slot %c, version %lu\n", 'A' + st.active,
              (unsigned long)st.active_version);
    if (st.pending != LOG_NONE)
        print("boot: pending slot %c, version %lu, "
              "%lu of %u trials\n",
              'A' + st.pending, (unsigned long)st.pending_version,
              (unsigned long)st.attempts, LOG_MAX_ATTEMPTS);
}

int main(void)
{
    uart_init(HZ);
    ticks_init();
    uint32_t csr = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;
    print("\nboot: reset by %s\n",
          csr & RCC_CSR_IWDGRSTF ? "the watchdog" :
          csr & RCC_CSR_SFTRSTF ? "software" :
          csr & RCC_CSR_BORRSTF ? "power-on" :
          csr & RCC_CSR_PINRSTF ? "the NRST pin" : "?");
    log_read(&st);
    show_state();

    int len = receive(WINDOW_MS);
    if (len != -1) {
        print("boot: update mode\n");
        update_mode(len);
    }

    for (;;) {
        log_read(&st);
        if (st.pending != LOG_NONE) {
            int p = st.pending;
            if (st.attempts < LOG_MAX_ATTEMPTS
                && image_check(slot_addr(p)) == IMAGE_OK) {
                static char how[] = "trial 0 of 3";
                uint32_t n = st.attempts + 1u;
                how[6] = (char)('0' + n);
                log_append(&st, LOG_ATTEMPT, p, n);
                start(p, how);
            }
            print("boot: slot %c, version %lu: rejected\n", 'A' + p,
                  (unsigned long)st.pending_version);
            log_append(&st, LOG_REJECT, p, st.pending_version);
        }
        if (st.active != LOG_NONE) {
            enum image_result r = image_check(slot_addr(st.active));
            if (r == IMAGE_OK)
                start(st.active, "confirmed");
            print("boot: slot %c: %s\n", 'A' + st.active,
                  image_result_name(r));
        }
        print("boot: nothing to start: waiting for an update\n");
        update_mode(receive(FOREVER));
    }
}
