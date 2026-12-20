! fxrom.bin's start: magic, the entry code, where fx_info and the effects' names are
    .section .head, "ax"
    .long 0x3446584C                 ! "LXF4"
    .long fx_info, fx_names, 0
    .global fx_entry
fx_entry:                            ! (at +0x10) r13 is the engine's: kept here, like pr and mac
    mov.l r13,@-r15
    sts.l pr,@-r15
    sts.l macl,@-r15
    sts.l mach,@-r15
    mov r15,r1
    mov r4,r0
    cmp/eq #2,r0                     ! OP_RENDER: on a stack of its own, the last 8 KB of its work memory
    bf 3f
    mov.l @(4,r6),r1                 ! (job->ring)
    mov.l 2f,r0
    mov.l @r0,r0
    add r0,r1                        ! (+ MEMSIZE: fx_info[2])
3:  mov r15,r0
    mov r1,r15
    mov.l r0,@-r15
    mov.l 1f,r0
    jsr @r0
    nop
    mov.l @r15,r15
    lds.l @r15+,mach
    lds.l @r15+,macl
    lds.l @r15+,pr
    rts
    mov.l @r15+,r13
    .align 2
1:  .long fx_main
2:  .long fx_info + 8
