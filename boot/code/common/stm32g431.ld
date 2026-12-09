/* stm32g431.ld - a program that owns the whole chip: 128 KB flash
 * at 0x08000000, 32 KB SRAM at 0x20000000 (DS12589 §3.5). */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}
INCLUDE sections.ld
