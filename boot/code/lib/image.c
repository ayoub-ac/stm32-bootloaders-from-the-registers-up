/*
 * image.c - is there a program in this slot we may start? Every test
 * reads only flash; none of them trusts a field it has not checked.
 */
#include "crc.h"
#include "image.h"
#include "layout.h"

enum image_result image_check(uint32_t slot_addr)
{
    const struct image_header *h = image_header_at(slot_addr);
    uint32_t vectors = slot_addr + MAP_HEADER_SIZE;

    if (h->magic != IMAGE_MAGIC)
        return IMAGE_NO_MAGIC;
    if (h->header_version != 1u
        || crc32_hw(h, 28) != h->header_crc)
        return IMAGE_BAD_HEADER;
    if (h->size < 8u || h->size > MAP_SLOT_SIZE - MAP_HEADER_SIZE)
        return IMAGE_TOO_BIG;
    if (h->vectors != vectors)          /* linked for the other one */
        return IMAGE_WRONG_SLOT;
    if (crc32_hw((const void *)vectors, h->size) != h->crc)
        return IMAGE_BAD_CRC;

    /* Word 0: the initial stack pointer, inside SRAM and 8-byte
     * aligned. Word 1: the reset handler, inside the program, with
     * bit 0 set for Thumb code (PM0214 §2.3.4). */
    const uint32_t *vt = (const uint32_t *)vectors;
    uint32_t sp = vt[0], pc = vt[1];
    if (sp < MAP_RAM_ADDR + 8u || sp > MAP_RAM_ADDR + MAP_RAM_SIZE
        || (sp & 7u) || !(pc & 1u)
        || pc < vectors || pc >= vectors + h->size)
        return IMAGE_BAD_VECTORS;
    return IMAGE_OK;
}

const char *image_result_name(enum image_result r)
{
    static const char *const names[] = {
        "ok", "no image", "bad header", "too big", "linked for the "
        "other slot", "bad CRC", "bad vector table",
    };
    return (unsigned)r < sizeof names / sizeof names[0]
           ? names[r] : "?";
}
