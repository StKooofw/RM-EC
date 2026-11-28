ENTRY(Reset_Handler)

/* STM32H723xG, DS13313. Only fixed SRAM capacities are declared. */
MEMORY
{
    FLASH (rx)   : ORIGIN = 0x08000000, LENGTH = 1M
    ITCM (rwx)   : ORIGIN = 0x00000000, LENGTH = 64K
    DTCM (rw)    : ORIGIN = 0x20000000, LENGTH = 128K
    AXI (rw)     : ORIGIN = 0x24000000, LENGTH = 128K
    SRAM1 (rw)   : ORIGIN = 0x30000000, LENGTH = 16K
    SRAM2 (rw)   : ORIGIN = 0x30004000, LENGTH = 16K
    SRAM4 (rw)   : ORIGIN = 0x38000000, LENGTH = 16K
    BKPSRAM (rw) : ORIGIN = 0x38800000, LENGTH = 4K
}

_estack = ORIGIN(DTCM) + LENGTH(DTCM);
__stack_size__ = 4K;
__stack_limit__ = _estack - __stack_size__;

SECTIONS
{
    .isr_vector ORIGIN(FLASH) : {
        KEEP(*(.isr_vector))
    } > FLASH

    .text : {
        *(.text .text.*)
        *(.glue_7 .glue_7t)
    } > FLASH

    .rodata : {
        *(.rodata .rodata.*)
    } > FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM.exidx : {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } > FLASH

    .preinit_array : {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } > FLASH

    .init_array : {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
    } > FLASH

    .data : ALIGN(4) {
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);
        _edata = .;
    } > DTCM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4) {
        _sbss = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > DTCM
    __heap_start__ = _ebss;
    __heap_end__ = __heap_start__;

    .spi_dma (NOLOAD) : ALIGN(32) { *(.spi_dma) } > SRAM1
    .stack __stack_limit__ (NOLOAD) : {
        . += __stack_size__;
    } > DTCM

    .ARM.attributes 0 : { KEEP(*(.ARM.attributes)) }
    /DISCARD/ : { *(.note.GNU-stack) }
}

ASSERT(ADDR(.isr_vector) == ORIGIN(FLASH), "Vector table must start at Flash base")
ASSERT((ADDR(.isr_vector) & 0x3ff) == 0, "Vector table must be 1 KiB aligned")
ASSERT(SIZEOF(.isr_vector) > 0 && SIZEOF(.isr_vector) <= 1K, "Invalid vector table size")
ASSERT((_estack & 7) == 0, "Stack must be 8-byte aligned")
ASSERT(_ebss <= __stack_limit__, "DTCM data overlaps stack")
ASSERT(LOADADDR(.data) + SIZEOF(.data) <= ORIGIN(FLASH) + LENGTH(FLASH), "Flash overflow")
