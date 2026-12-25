#ifndef HW_H
#define HW_H
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
/* 1: pieces fall at the same real speed on 50 Hz and 60 Hz consoles.
   0: run at the console's refresh, about 17% slower on PAL, as the CD-i did. */
#define SAME_SPEED_EVERYWHERE 1
#define SCREEN_W 352
#define SCREEN_H 240
#define CROP 16                         /* columns of the 384-wide art lost at each side */
#define LAYER0 ((volatile u8 *)0x25E00000)   /* game and backgrounds */
#define LAYER1 ((volatile u8 *)0x25E40000)   /* video, shows through colour 0 */
enum { B_RIGHT=0x8000,B_LEFT=0x4000,B_DOWN=0x2000,B_UP=0x1000,B_START=0x0800,B_A=0x0400,B_C=0x0200,B_B=0x0100,
       B_R=0x0080,B_X=0x0040,B_Y=0x0020,B_Z=0x0010,B_L=0x0008 };
extern volatile u32 clock60;            /* counts 60 a second on every console */
extern int is_pal;
void hw_init(void);
void wait_until(u32 t);                 /* wait for clock60 to reach t */
void wait_60ths(u32 n);
void pad_pause(int on);                 /* stop asking for the pad, so the controller chip is free */
void smpc_command(int c);
u32 read_pad(void);                     /* buttons held now, B_* */
void set_palette(int bank, const u32 *rgb, int n);
void video_in_front(int on);            /* 1: layer 1 covers layer 0, and its colour 0 is see-through */
void set_brightness(int b);             /* 0 black .. 32 normal */
void irq_restore(void);                 /* after the BIOS's save-memory routines */
#endif
