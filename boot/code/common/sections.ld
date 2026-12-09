/* sections.ld - where code and data go; included by every linker
 * script after its MEMORY block (FLASH and RAM regions). */
ENTRY(Reset_Handler)

/* Stack for main() and every exception handler (MSP). */
_min_stack = 2K;

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(8);
    } > FLASH

    .ARM.exidx : { *(.ARM.exidx*) } > FLASH

    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.ramfunc*)    /* code that must run from RAM */
        *(.data*)
        . = ALIGN(8);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
    ASSERT(_ebss + _min_stack <= _estack, "RAM overflow")
    /* The end of the program in flash: what objcopy writes. */
    _flash_end = LOADADDR(.data) + SIZEOF(.data);
}
