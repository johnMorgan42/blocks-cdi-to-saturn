! Saturn boot header. ipblobs/sys_sec.bin is Sega's own copyrighted boot code, which the BIOS
! insists on. It is not ours to share: the converter takes it from the user's own disc.
        .text
        .align 2
start:  .ascii "SEGA SEGASATURN "
        .ascii "SEGA TP HOMEBREW"
        .ascii "TETRISCDI "
        .ascii "V0.100"
        .ascii "20261223"
        .ascii "CD-1/1  "
        .ascii "JTUE      "
        .ascii "      "
        .ascii "J               "
        .ascii "TETRIS CD-I FOR SATURN          "
        .ascii "                                "
        .ascii "                                "
        .ascii "                "
        .long 0,0,0,0
        .long IP_SIZE
        .long 0x06002000,0,0x06001000
first:  .long 0x06004000,READ_SIZE,0,0
        .ifdef WITH_BOOT
        .incbin "ipblobs/sys_sec.bin"
        .else
        .fill 3328
        .endif
        .macro region name                  /* the BIOS looks for the exact words, padded to 28 letters */
        bra     . + 32
        nop
        .ascii "\name"
        .endm
        region  "For JAPAN.                  "
        region  "For TAIWAN and PHILIPINES.  "
        region  "For USA and CANADA.         "
        region  "For EUROPE.                 "
        mov.l   1f,r1                       /* the BIOS has loaded the program by now: start it */
        jmp     @r1
        nop
        .align 2
1:      .long   0x06004000
        .fill 256
        .equ IP_SIZE, . - start
