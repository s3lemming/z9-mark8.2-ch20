.text
.balign 4
.global af_press_body
.type af_press_body,%function
af_press_body:
    str x20,[sp,#-0x20]!
    b press_continue
.global af_release_body
.type af_release_body,%function
af_release_body:
    str x20,[sp,#-0x20]!
    b release_continue
