/* Simple linker script for a Linux application */

ENTRY(_start)

MEMORY
{
    text (rx)  : ORIGIN = 0x400000, LENGTH = 512K
    rodata (r) : ORIGIN = 0x480000, LENGTH = 128K
    data (rw)  : ORIGIN = 0x500000, LENGTH = 128K
    bss  (rw)  : ORIGIN = 0x580000, LENGTH = 128K
}

SECTIONS
{
    /* Text section */
    . = 0x400000;
    .text : {
        *(.text)
        *(.text.*)
        KEEP(*(SORT(.sec*)))
    }

    /* Read-only data */
    .rodata (READONLY) : ALIGN(4) {
        *(.rodata)
        *(.rodata.*)
    }

    /* Data section */
    .data : {
        *(.data)
        *(.data.*)
    }

    /* BSS section */
    .bss : {
        *(.bss)
        *(.bss.*)
        *(COMMON)
    }
}

