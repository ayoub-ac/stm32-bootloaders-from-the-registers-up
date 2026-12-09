/*
 * layout.h - the book's flash map (Figure 1.2): 64 pages of 2 KB
 * from 0x08000000 (RM0440 §5.3.1, Table 28). Read by C code, by the
 * linker scripts through the C preprocessor, and by tools/mkimage.py
 * and tools/blflash.py: plain numbers only, no suffixes.
 */
#ifndef LAYOUT_H
#define LAYOUT_H

#define MAP_PAGE_SIZE    0x800        /* 2 KB, one erase unit */
#define MAP_BOOT_ADDR    0x08000000   /* pages 0-7: the bootloader */
#define MAP_BOOT_SIZE    0x4000       /* 16 KB */
#define MAP_LOG_ADDR     0x08004000   /* pages 8-9: the boot log */
#define MAP_LOG_PAGES    2
#define MAP_SLOT_A       0x08005000   /* pages 10-36: slot A */
#define MAP_SLOT_B       0x08012800   /* pages 37-63: slot B */
#define MAP_SLOT_SIZE    0xD800       /* 54 KB, 27 pages each */
#define MAP_HEADER_SIZE  0x200        /* image header; the vector
                                         table follows, 512-byte
                                         aligned */
#define MAP_RAM_ADDR     0x20000000
#define MAP_RAM_SIZE     0x8000       /* 32 KB in all */

#endif
