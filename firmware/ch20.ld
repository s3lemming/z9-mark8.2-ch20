m8_native_write_error = 0x40ea7744;
m8_native_write_next = 0x40ea774c;
m8_source_continue = 0x40c0d534;
m8_parent_RAW_compose = 0x44f7bfac;
m8_native_reuse_continue = 0x41037b9c;
SECTIONS {
    .post 0x401fe8b0 : { *(.post) }
    .slow 0x401fd3a0 : { *(.slow) }
    . = 0x44f87b80;
    .text : { *(.text*) *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
m8_sync_entry_continue = 0x40704e7c;
m8_sync_work_continue = 0x4070b8dc;
m8_native_activity_begin = 0x40877114;
m8_native_activity_end = 0x40877270;

m8_parent_file_writer = 0x44f74790;
m8_native_wait_tick = 0x40187b00;
m8_native_timestamp = 0x40c7d438;
m8_native_photo_properties = 0x406c8d8c;
m8_native_key_continue = 0x40fdca94;
m8_native_GPIO_continue = 0x40fd951c;

m8_native_d2_decrement_continue = 0x40fdd1f4;
m8_native_d2_decrement_skip = 0x40fdd244;

m8_original_ordinary_submit = 0x40ea0b80;
m8_original_ordinary_return_continue = 0x40f92fc8;

m8_sync_after_begin = 0x40704e8c;

ASSERT(SIZEOF(.data)==0 && SIZEOF(.bss)==0 && SIZEOF(.slow)<=0x1160,"unexpected data or slow section overflow")
m8_rom_0x40f9d344 = 0x40f9d344;
m8_rom_0x40f9d0f4 = 0x40f9d0f4;
m82_resume_refresh = 0x40f9d0f8;

ASSERT(SIZEOF(.post)<=0x750,"post section overflow")

ASSERT(SIZEOF(.text)<=21608,"CH20 text overflow")
