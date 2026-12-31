MEMORY {
    PATCH (rwx) : ORIGIN = 0x00209c00, LENGTH = 0x00001400
}

SECTIONS {
    .text 0x00209c00 : {
        *(.text*)
        *(.rodata*)
    } > PATCH

    .data : ALIGN(4) {
        *(.data*)
    } > PATCH

    .bss : ALIGN(4) {
        *(.bss*)
        *(COMMON)
    } > PATCH

    /DISCARD/ : {
        *(.ARM.exidx*)
        *(.ARM.attributes*)
        *(.comment*)
    }
}
