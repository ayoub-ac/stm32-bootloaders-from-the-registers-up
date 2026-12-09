/* crc - the CRC unit against plain C and against zlib's check value,
 * then the cost of checking a whole 54 KB slot, timed at 170 MHz. */
#include "stm32g4xx.h"
#include "clock.h"
#include "crc.h"
#include "cycles.h"
#include "layout.h"
#include "print.h"
#include "uart.h"

int main(void)
{
    clock_init();
    uart_init(APB1_HZ);
    cycles_init();
    print("\ncrc\n");

    static const char check[] = "123456789";
    print("\"123456789\": unit 0x%08lx, C 0x%08lx "
          "(zlib: 0xcbf43926)\n",
          (unsigned long)crc32_hw(check, 9),
          (unsigned long)crc32_sw(check, 9));

    /* Every length from 0 to 16 and every start offset 0 to 3: the
     * word loop and the leftover bytes must agree with plain C. */
    static const uint8_t bytes[20] = {
        0x00, 0xFF, 0x55, 0xAA, 0x01, 0x80, 0x12, 0x34, 0x56, 0x78,
        0x9A, 0xBC, 0xDE, 0xF0, 0x0F, 0xF0, 0x31, 0x41, 0x59, 0x26,
    };
    unsigned agree = 0;
    for (unsigned off = 0; off < 4; off++)
        for (unsigned len = 0; len <= 16; len++)
            agree += crc32_hw(bytes + off, len)
                     == crc32_sw(bytes + off, len);
    print("lengths 0-16 at offsets 0-3: %u of 68 agree\n", agree);

    const void *slot = (const void *)MAP_SLOT_A;
    uint32_t t0 = cycles_now();
    uint32_t hw = crc32_hw(slot, MAP_SLOT_SIZE);
    uint32_t t1 = cycles_now();
    uint32_t sw = crc32_sw(slot, MAP_SLOT_SIZE);
    uint32_t t2 = cycles_now();
    print("slot A, %u bytes: unit 0x%08lx in %lu us, "
          "C 0x%08lx in %lu us\n",
          MAP_SLOT_SIZE, (unsigned long)hw,
          (unsigned long)((t1 - t0) / 170u), (unsigned long)sw,
          (unsigned long)((t2 - t1) / 170u));
    print("done\n");
    for (;;) {
    }
}
