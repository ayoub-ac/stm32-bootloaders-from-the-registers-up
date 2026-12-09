/* big - hello with 40 KB of constant data, so that an update takes
 * seconds and a reset can land in the middle of it (Chapter 9). */
#include "stm32g4xx.h"
#include "app.h"
#include "crc.h"
#include "iwdg.h"
#include "print.h"

#define FILL 40960u
#define B(i) ((uint8_t)((i) * 7u + 3u))
#define B4(i) B(i), B(i + 1), B(i + 2), B(i + 3)
#define B16(i) B4(i), B4(i + 4), B4(i + 8), B4(i + 12)
#define B64(i) B16(i), B16(i + 16), B16(i + 32), B16(i + 48)
#define B256(i) B64(i), B64(i + 64), B64(i + 128), B64(i + 192)
#define B1K(i) B256(i), B256(i + 256), B256(i + 512), B256(i + 768)
#define B4K(i) B1K(i), B1K(i + 1024), B1K(i + 2048), B1K(i + 3072)
#define B8K(i) B4K(i), B4K(i + 4096)

static const uint8_t fill[FILL] = {
    B8K(0), B8K(8192), B8K(16384), B8K(24576), B8K(32768)
};

int main(void)
{
    app_init();
    print("\nbig: version %lu in slot %c, data CRC 0x%08lx\n",
          (unsigned long)app_version(), 'A' + app_slot(),
          (unsigned long)crc32_hw(fill, FILL));
    int c = app_confirm();
    print("big: %s\n", c > 0 ? "confirmed" :
          c == 0 ? "nothing to confirm" : "confirm failed");
    for (;;)
        iwdg_kick();
}
