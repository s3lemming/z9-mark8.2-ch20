.text
/* 40869150, all native arguments and LR already saved. At fixed SP
 * the unused [0,8) slot is also the ninth argument via the tail stub.
 * Native temporaries begin at +8. Never keep a pin in a shared token. */
.global m8_number_begin
.type m8_number_begin, %function
m8_number_begin:
    mov x27, x30
    bl m8_number_reserve
    str x0, [sp]
    mov x30, x27
    add w27, w28, #2
    ret
/* 408692e4, unique join after success notification, unlock on error
 * and invalid input. Release the same instance, even on stock paths. */
.global m8_number_end
.type m8_number_end, %function
m8_number_end:
    ldr x8, [sp]
    cbz x8, 2f
    bic x8, x8, #1
    mov x9, #27472
    add x8, x8, x9
1:  ldxr w9, [x8]
    sub w9, w9, #1
    stlxr w10, w9, [x8]
    cbnz w10, 1b
2:  mov w0, w27
    ret
.global m8_number_stub
.type m8_number_stub, %function
m8_number_stub:
    mov x7, x21
    b m8_delayed_number
.global m8_writer_stub
.type m8_writer_stub, %function
m8_writer_stub:
    mov x3, x25
    b m8_delayed_writer
.global m8_activity_begin_stub
.type m8_activity_begin_stub, %function
m8_activity_begin_stub:
    mov x1, x25
    b m8_file_activity_begin
#ifdef M8_PREACQUIRE
.global m8_original_key_dispatch
.type m8_original_key_dispatch, %function
m8_original_key_dispatch:
    stp x23, x22, [sp, #-0x30]!
    b m8_native_key_continue
.global m8_original_GPIO_input
.type m8_original_GPIO_input, %function
m8_original_GPIO_input:
    stp x19, x30, [sp, #-0x10]!
    b m8_native_GPIO_continue
#endif

.balign 4

/* The native FS-sync wrapper saves X19/LR at+10 and X21/X20 at+0.
 * Extend only its own frame by16 bytes for a per-call acquisition flag. */
.extern m8_sync_entry_continue
.extern m8_sync_after_begin
.extern m8_sync_defer_activity
.extern m8_sync_work_continue
.extern m8_native_activity_begin
.extern m8_native_activity_end
.global m8_sync_entry_stub
.type m8_sync_entry_stub,%function
m8_sync_entry_stub:
    stp x21,x20,[sp,#-0x30]!
    stp x19,x30,[sp,#0x10]
    mov x19,x0
    bl m8_sync_defer_activity
    cbnz w0,2f
    /* Original native order: activity begins before40704E9C takes the
     * filesystem mutex, even when the later native volume work is skipped. */
    mov w8,#2
    str w8,[sp,#0x20]
    ldr w0,[x19,#0x40]
    bl m8_native_activity_begin
    b m8_sync_after_begin
2:
    str xzr,[sp,#0x20]
    b m8_sync_after_begin
.size m8_sync_entry_stub,.-m8_sync_entry_stub

/* The caller saves X0 and LR first. X8 is either saved separately
 * or replaced with the reuse result. Scratch X16 is saved before MRS.
 * These two leaves make no SP adjustment and never call out. */
.Lsave_volatile:
    stp x1,x2,[sp,#16]
    stp x3,x4,[sp,#32]
    stp x5,x6,[sp,#48]
    stp x7,x9,[sp,#64]
    stp x10,x11,[sp,#80]
    stp x12,x13,[sp,#96]
    stp x14,x15,[sp,#112]
    stp x16,x17,[sp,#128]
    mrs x16,nzcv
    stp x18,x16,[sp,#144]
    ret
.Lrestore_volatile:
    ldp x18,x16,[sp,#144]
    msr nzcv,x16
    ldp x1,x2,[sp,#16]
    ldp x3,x4,[sp,#32]
    ldp x5,x6,[sp,#48]
    ldp x7,x9,[sp,#64]
    ldp x10,x11,[sp,#80]
    ldp x12,x13,[sp,#96]
    ldp x14,x15,[sp,#112]
    ldp x16,x17,[sp,#128]
    ret

/* Native4070B854 reaches this point only when its own state>=2 branch
 * selected actual sync work. Other callers retain the displaced MOV only.
 * At this point no native BL has changed its entry LR. */
.global m8_sync_work_stub
.type m8_sync_work_stub,%function
m8_sync_work_stub:
    stp x0,x30,[sp,#-176]!
    stp x8,x19,[sp,#160]
    bl .Lsave_volatile
    ldr x30,[sp,#8]
    movz x16,#0x4ec0
    movk x16,#0x4070,lsl #16
    cmp x30,x16
    b.ne 1f
    /* Flag2 means this exact wrapper already called the real native begin.
     * Read its extra frame only after verifying the native caller LR. */
    ldr w16,[sp,#240]
    cmp w16,#2
    b.eq 1f
    ldr x8,[sp,#192]
    ldr w0,[x8,#0x40]
    bl m8_native_activity_begin
    mov w8,#1
    str w8,[sp,#240]
1:
    bl .Lrestore_volatile
    ldp x8,x19,[sp,#160]
    ldp x0,x30,[sp],#176
    mov w9,w1
    b m8_sync_work_continue
.size m8_sync_work_stub,.-m8_sync_work_stub

.global m8_sync_end_stub
.type m8_sync_end_stub,%function
m8_sync_end_stub:
    ldr w1,[sp,#0x20]
    cbz w1,1f
    b m8_native_activity_end
1:
    movz w0,#0x80
    movk w0,#0x435,lsl #16
    ret
.size m8_sync_end_stub,.-m8_sync_end_stub
.global m8_complete_stub
.type m8_complete_stub,%function
m8_complete_stub:
    mov x2,x8
    mov x3,x25
    b m8_jpeg_complete
.size m8_complete_stub,.-m8_complete_stub

.balign 4
.global m8_cache_reuse_stub
.type m8_cache_reuse_stub,%function
m8_cache_reuse_stub:
    stp x0,x30,[sp,#-160]!
    bl .Lsave_volatile
    mov x0,x21
    bl m8_cache_reuse_guard
    mov w8,w0
    bl .Lrestore_volatile
    ldp x0,x30,[sp],#160
    b m8_native_reuse_continue
.size m8_cache_reuse_stub,.-m8_cache_reuse_stub

.balign 4
.global m8_RAW_compose_stub
.type m8_RAW_compose_stub,%function
m8_RAW_compose_stub:
    stp x0,x1,[sp,#-32]!
    stp x2,x30,[sp,#16]
    mov x0,x20
    mov x3,x19
    mov w2,w1
    ldr x1,[sp,#16]
    bl m8_before_RAW_compose
    mov w16,w0
    ldp x2,x30,[sp,#16]
    ldp x0,x1,[sp],#32
    cbz w16,1f
    b m8_parent_RAW_compose
1:
    ret
.size m8_RAW_compose_stub,.-m8_RAW_compose_stub

.balign 4
.global m8_source_stub
.type m8_source_stub,%function
m8_source_stub:
    stp x0,x30,[sp,#-256]!
    stp x8,x19,[sp,#160]
    stp x20,x21,[sp,#176]
    stp x22,x23,[sp,#192]
    stp x24,x25,[sp,#208]
    stp x26,x27,[sp,#224]
    stp x28,x29,[sp,#240]
    bl .Lsave_volatile
    mov w0,w1
    bl m8_source_complete
    bl .Lrestore_volatile
    ldp x8,x19,[sp,#160]
    ldp x20,x21,[sp,#176]
    ldp x22,x23,[sp,#192]
    ldp x24,x25,[sp,#208]
    ldp x26,x27,[sp,#224]
    ldp x28,x29,[sp,#240]
    ldp x0,x30,[sp],#256
    movk w0,#0x410b,lsl #16
    b m8_source_continue
.size m8_source_stub,.-m8_source_stub

/* Restore parent mark3's hidden X19 job and X20 request for a format-1
 * single packet. Caller already verified the exact job and R. */
.balign 4
.global m81_resume_header
.type m81_resume_header,%function
m81_resume_header:
    stp x19,x20,[sp,#-32]!
    str x30,[sp,#16]
    sub x19,x0,#0x108
    mov x20,x1
    mov x2,x0
    mov w0,wzr
    mov w1,#1
    bl m8_parent_RAW_compose
    ldr x30,[sp,#16]
    ldp x19,x20,[sp],#32
    ret
.size m81_resume_header,.-m81_resume_header

/* Called only by the two throttled GUI branches. W8 is unsigned
 * elapsed ticks (0..49); W0/W1 are the original pending property and value.
 * The original setter's X0 is observable by the caller. Keep X18 untouched. */
#ifdef M8_PREACQUIRE
.text
.balign 4

/* This site is reached only on unsigned elapsed < 50 in the
 * regular GUI path. Keep the pending setter and the original retry even
 * if the following native display checks defer this frame. Only admit
 * a fresh, scoped PRE colour change from the primary query caller.
 * No extra polling, layer writes, source ownership or timer resets. */
.global m8_ui_transition
.type m8_ui_transition,%function
m8_ui_transition:
    cmp w8, #20
    b.lo m8_ui_rearm
    ldr x9, [sp, #0x78]
    mov w10, #0xd618
    movk w10, #0x4045, lsl #16
    cmp x9, x10
    b.ne m8_ui_rearm
    sub x9, x25, #0x19, lsl #12
    ldrb w10, [x9, #0x501]
    ldrb w9, [x9, #0xba1]
    eor w9, w9, w10
    cmp w9, #1
    b.ne m8_ui_rearm
    lsr w10, w10, #1
    cmp w10, #1
    b.ne m8_ui_rearm
    stp x8, x30, [sp, #-32]!
    bl m8_ui_rearm
    str x0, [sp, #16]
    bl m8_icon_refresh_scope
    mov w9, w0
    ldr x0, [sp, #16]
    ldp x8, x30, [sp], #32
    cbz w9, 1f
    b m8_ui_native_refresh
1:  ret
.size m8_ui_transition,.-m8_ui_transition
.global m8_ui_rearm
.type m8_ui_rearm,%function
m8_ui_rearm:
    stp x8, x30, [sp, #-32]!
    bl m8_ui_original_setter
    str x0, [sp, #16]
    mov x9, #0x57e0
    movk x9, #0x032d, lsl #16
    movk x9, #0x000a, lsl #32
    ldrb w9, [x9]
    cbnz w9, 1f
    bl m8_icon_refresh_scope
    cbz w0, 1f
    ldr w8, [sp]
    mov w0, #0x14
    mov w1, #50
    sub w1, w1, w8
    mov x2, #0xc9a4
    movk x2, #0x4041, lsl #16
    bl m8_ui_register_slot
1:
    ldr x0, [sp, #16]
    ldp x8, x30, [sp], #32
    ret
.size m8_ui_rearm,.-m8_ui_rearm
#endif

/* Resolve fixed ROM calls at final link, not at assembly. */
.global m8_rom_0x40185064
.hidden m8_rom_0x40185064
.set m8_rom_0x40185064,0x40185064
.global m8_rom_0x401855e0
.hidden m8_rom_0x401855e0
.set m8_rom_0x401855e0,0x401855e0
.global m8_rom_0x406a3f54
.hidden m8_rom_0x406a3f54
.set m8_rom_0x406a3f54,0x406a3f54
.global m8_rom_0x406caaa8
.hidden m8_rom_0x406caaa8
.set m8_rom_0x406caaa8,0x406caaa8
.global m8_rom_0x406cab34
.hidden m8_rom_0x406cab34
.set m8_rom_0x406cab34,0x406cab34
.global m8_rom_0x4085dab8
.hidden m8_rom_0x4085dab8
.set m8_rom_0x4085dab8,0x4085dab8
.global m8_rom_0x408696b0
.hidden m8_rom_0x408696b0
.set m8_rom_0x408696b0,0x408696b0
.global m8_rom_0x408699c8
.hidden m8_rom_0x408699c8
.set m8_rom_0x408699c8,0x408699c8
.global m8_rom_0x4086fbe0
.hidden m8_rom_0x4086fbe0
.set m8_rom_0x4086fbe0,0x4086fbe0
.global m8_rom_0x40871eec
.hidden m8_rom_0x40871eec
.set m8_rom_0x40871eec,0x40871eec
.global m8_rom_0x408786c4
.hidden m8_rom_0x408786c4
.set m8_rom_0x408786c4,0x408786c4
.global m8_rom_0x40878744
.hidden m8_rom_0x40878744
.set m8_rom_0x40878744,0x40878744
.global m8_rom_0x40c002a0
.hidden m8_rom_0x40c002a0
.set m8_rom_0x40c002a0,0x40c002a0
.global m8_rom_0x40d30458
.hidden m8_rom_0x40d30458
.set m8_rom_0x40d30458,0x40d30458
.global m8_rom_0x40d30498
.hidden m8_rom_0x40d30498
.set m8_rom_0x40d30498,0x40d30498
.global m8_rom_0x40d5f864
.hidden m8_rom_0x40d5f864
.set m8_rom_0x40d5f864,0x40d5f864
.global m8_rom_0x40f9e914
.hidden m8_rom_0x40f9e914
.set m8_rom_0x40f9e914,0x40f9e914
.global m8_rom_0x40f9fe58
.hidden m8_rom_0x40f9fe58
.set m8_rom_0x40f9fe58,0x40f9fe58
.global m8_rom_0x40fdaa90
.hidden m8_rom_0x40fdaa90
.set m8_rom_0x40fdaa90,0x40fdaa90
.global m8_rom_0x40fddeb8
.hidden m8_rom_0x40fddeb8
.set m8_rom_0x40fddeb8,0x40fddeb8
.global m8_rom_0x41016980
.hidden m8_rom_0x41016980
.set m8_rom_0x41016980,0x41016980
.global m8_rom_0x410db64c
.hidden m8_rom_0x410db64c
.set m8_rom_0x410db64c,0x410db64c
.global m8_rom_0x4118b65c
.hidden m8_rom_0x4118b65c
.set m8_rom_0x4118b65c,0x4118b65c

.global m8_rom_0x403e73ec
.hidden m8_rom_0x403e73ec
.set m8_rom_0x403e73ec,0x403e73ec

.global m8_rom_0x404075b4
.hidden m8_rom_0x404075b4
.set m8_rom_0x404075b4,0x404075b4

.global m8_rom_0x40ec7ca0
.hidden m8_rom_0x40ec7ca0
.set m8_rom_0x40ec7ca0,0x40ec7ca0

.global m8_rom_0x40ec7cd8
.hidden m8_rom_0x40ec7cd8
.set m8_rom_0x40ec7cd8,0x40ec7cd8

.global m8_rom_0x4118b6c4
.hidden m8_rom_0x4118b6c4
.set m8_rom_0x4118b6c4,0x4118b6c4

.global m8_rom_0x40d2fa18
.hidden m8_rom_0x40d2fa18
.set m8_rom_0x40d2fa18,0x40d2fa18
