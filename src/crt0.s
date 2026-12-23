        .section .start,"ax"
        .global _start
        .align 2
_start: mov     #0xF0,r0
        extu.b  r0,r0
        ldc     r0,sr
        mov.l   stk,r15
        mov.l   bss0,r1
        mov.l   bss1,r2
        mov     #0,r0
1:      cmp/hs  r2,r1
        bt      2f
        mov.l   r0,@r1
        bra     1b
        add     #4,r1
2:      mov.l   m,r1
        jsr     @r1
        nop
3:      bra     3b
        nop
        .align 2
stk:    .long   0x060FFF00
bss0:   .long   __bss_start
bss1:   .long   __bss_end
m:      .long   _main
        .global _slave_start
        .align 2
_slave_start: mov #0xF0,r0
        extu.b  r0,r0
        ldc     r0,sr
        mov.l   stk2,r15
        mov.l   m2,r1
        jmp     @r1
        nop
        .align 2
stk2:   .long   0x060FFB00
m2:     .long   _slave_main
        .section .assets,"a"
        .align 4
        .global _assets
_assets: .incbin "assets.bin"
