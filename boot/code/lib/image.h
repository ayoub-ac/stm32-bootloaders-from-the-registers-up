#ifndef IMAGE_H
#define IMAGE_H
#include <stdint.h>

/* The header tools/mkimage.py puts in front of every application:
 * the first 32 bytes of a slot; the vector table starts
 * MAP_HEADER_SIZE bytes in (layout.h). */
#define IMAGE_MAGIC  0x474D4942u        /* "BIMG" in memory order */

struct image_header {
    uint32_t magic;
    uint32_t header_version;    /* 1 */
    uint32_t size;              /* program bytes after the header */
    uint32_t version;           /* the application's version number */
    uint32_t crc;               /* CRC-32 of those bytes */
    uint32_t vectors;           /* where its vector table must be */
    uint32_t reserved;
    uint32_t header_crc;        /* CRC-32 of the 28 bytes above */
};

enum image_result {
    IMAGE_OK, IMAGE_NO_MAGIC, IMAGE_BAD_HEADER, IMAGE_TOO_BIG,
    IMAGE_WRONG_SLOT, IMAGE_BAD_CRC, IMAGE_BAD_VECTORS,
};

/* Check the image in the slot that starts at slot_addr. */
enum image_result image_check(uint32_t slot_addr);
const char *image_result_name(enum image_result r);
static inline const struct image_header *
image_header_at(uint32_t slot_addr)
{
    return (const struct image_header *)slot_addr;
}
#endif
