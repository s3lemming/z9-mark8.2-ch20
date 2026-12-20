/* CH20 entry addresses are supplied from the linked CH20 symbols. */
press_continue = 0x40d558ac;
release_continue = 0x40d5591c;
SECTIONS {
    . = 0x401fd000;
    .text : { *(.text*) *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
    ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0 && . <= 0x401fd3a0, "AF-ON section overflow")
}
