#include "hw.h"
#include "stream.h"
#define VDP2(o) (*(volatile u16 *)(0x25F80000 + (o)))
#define SMPC(o) (*(volatile u8 *)(0x20100000 + (o)))
#define SCU(o)  (*(volatile u32 *)(0x25FE0000 + (o)))
volatile u32 clock60; int is_pal;
#ifndef TEST
static
#endif
volatile u32 fields; static int frac;
static u32 vectors[128] __attribute__((aligned(1024)));

/* The SCU masks every interrupt each time it delivers one, so each handler must
   write the mask back before it returns. Not all emulators imitate this. */
#define UNMASK() (SCU(0xA0) = 0xBFFC)   /* V-blank start and end only */

static volatile u32 pad_now; static volatile int asked, pad_off;
static void vblank(void) __attribute__((interrupt_handler));
static void vblank(void) {
  SCU(0xA4) = ~1u;                      /* acknowledge V-blank-in */
  fields++;
#if SAME_SPEED_EVERYWHERE
  if (is_pal) { frac += 6; while (frac >= 5) { frac -= 5; clock60++; } }
  else
#endif
  clock60++;
  if (stream_flip >= 0) { VDP2(0x3C) = stream_flip ? 0x0030 : 0x0020; stream_flip = -1; }   /* show the new picture */
  /* Collect the pad data asked for at the end of the last V-blank. */
  if (asked && !(SMPC(0x63) & 1)) {
    u32 port = SMPC(0x21), id = SMPC(0x23), v = 0;      /* port 1: what is plugged in */
    if ((port & 0x0F) && (id & 0x0F) >= 2 && id != 0xFF && (id & 0xF0) != 0x20)
      v = ~((SMPC(0x25) << 8) | SMPC(0x27)) & 0xFFF8;
    pad_now = v; asked = 0;
    SMPC(0x01) = 0x40;                  /* finished: no more data wanted */
  }
  UNMASK();
}
/* The controller chip must not be asked just after V-blank starts, so ask at its end. */
static void vblank_end(void) __attribute__((interrupt_handler));
static void vblank_end(void) {
  SCU(0xA4) = ~2u;
  if (!asked && !pad_off && !(SMPC(0x63) & 1)) {
    SMPC(0x01) = 0x00; SMPC(0x03) = 0x0A; SMPC(0x05) = 0xF0;
    SMPC(0x63) = 1; SMPC(0x1F) = 0x10;
    asked = 1;
  }
  UNMASK();
}
static void ignore(void) __attribute__((interrupt_handler));
static void ignore(void) { SCU(0xA4) = 0; UNMASK(); }

/* Some emulators lose the PAL flag when they start without a BIOS, so time the
   refresh as well: about 3700 counts of CPU clock/128 at 60 Hz, 4400 at 50 Hz. */
static u32 timer(void) { u32 h = *(volatile u8 *)0xFFFFFE12; return h << 8 | *(volatile u8 *)0xFFFFFE13; }
static int refresh_is_50hz(void) {
  u32 f, t;
  *(volatile u8 *)0xFFFFFE16 = 2;       /* free-running timer: clock/128 */
  f = fields; while (fields == f) ;
  f = fields; while (fields == f) ;
  t = timer(); f = fields; while (fields - f < 2) ;
  return ((timer() - t) & 0xFFFF) > 2*4080;
}

void hw_init(void) {
  u32 i;
  /* A 352-wide picture needs the faster system clock. The BIOS routine at 0x320
     switches it (and resets the video chips); 0x324 holds the current setting. */
  /* Always: after some restarts on a real Saturn 0x324 said 1 while the clock was the slower
     one, and the 352-wide picture rolled on the TV (now and then, not every time). */
  (*(void (**)(int))0x26000320)(1);
  *(volatile u8 *)0xFFFFFE92 = 0x10; *(volatile u8 *)0xFFFFFE92 = 0x01;   /* cache: empty, then on */
  stream_boot();
  for (i = 0; i < 0x120; i += 2) VDP2(i) = 0;
  is_pal = VDP2(4) & 1;
  /* VDP1: nothing to draw, and its layer is hidden by priority 0 */
  *(volatile u16 *)0x25C00000 = 0x8000; *(volatile u16 *)0x25D00004 = 0;
  VDP2(0x0E) = 0x2300;                  /* 24-bit colour RAM, four separate VRAM banks */
  VDP2(0x10) = 0x44EE; VDP2(0x12) = 0xEEEE;   /* bank A0: layer 0 */
  VDP2(0x14) = 0xEEEE; VDP2(0x16) = 0xEEEE;
  VDP2(0x18) = 0x55EE; VDP2(0x1A) = 0xEEEE;   /* bank B0: layer 1 */
  VDP2(0x1C) = 0x55EE; VDP2(0x1E) = 0xEEEE;   /* bank B1: its second picture */
  VDP2(0x28) = 0x1212;                  /* both layers: 512x256 bitmap, 256 colours */
  VDP2(0x2C) = 0x0100;                  /* layer 1 uses the second palette */
  VDP2(0x3C) = 0x0020;                  /* layer 1 bitmap starts at 0x40000 */
  VDP2(0x78) = 1; VDP2(0x7C) = 1;       /* no zoom */
  VDP2(0x88) = 1; VDP2(0x8C) = 1;
  VDP2(0xAC) = 3; VDP2(0xAE) = 0xFFFF;  /* border colour: last word of VRAM */
  *(volatile u16 *)0x25E7FFFE = 0x8000;
  VDP2(0xF8) = 0x0102;                  /* layer 0 in front of layer 1 */
  VDP2(0x110) = 3; VDP2(0x112) = 0;     /* both layers follow brightness */
  VDP2(0x20) = 0x0203;                  /* both on; colour 0 see-through on layer 0 only */
  set_brightness(0);
  for (i = 0; i < 0x20000; i += 4) { *(volatile u32 *)(LAYER0 + i) = 0; *(volatile u32 *)(LAYER1 + i) = 0; }
  VDP2(0x00) = 0x8011;                  /* display on, 352x240 */
  for (i = 0; i < 128; i++) vectors[i] = (u32)ignore;
  vectors[0x40] = (u32)vblank; vectors[0x41] = (u32)vblank_end;
  __asm__ volatile ("ldc %0,vbr" :: "r"(vectors));
  *(volatile u16 *)0xFFFFFEE0 = 1;      /* interrupts bring their own vector number */
  SCU(0xA4) = 0; *(volatile u32 *)0x26000348 = 0xBFFC; UNMASK();     /* the BIOS's copy of the mask too: see irq_restore */
  __asm__ volatile ("ldc %0,sr" :: "r"(0));
  if (!is_pal) is_pal = refresh_is_50hz();
}
/* On a real Saturn the BIOS's save-memory routines leave the interrupts off: the V-blank
   handler never ran again, so clock60 stopped and the intro waited for ever on a black
   screen (emulators carry on). Put ours back as hw_init left them. The BIOS keeps its own
   copy of the SCU's mask at 0x06000348 and writes it back when it changes the mask, so
   ours goes there as well. */
void irq_restore(void) {
  __asm__ volatile ("ldc %0,sr" :: "r"(0xF0));
  __asm__ volatile ("ldc %0,vbr" :: "r"(vectors));
  *(volatile u16 *)0xFFFFFEE0 = 1;
  *(volatile u32 *)0x26000348 = 0xBFFC; UNMASK();
  __asm__ volatile ("ldc %0,sr" :: "r"(0));
}
void wait_until(u32 t) { while ((int)(clock60 - t) < 0) stream_poll(); }
void wait_60ths(u32 n) { wait_until(clock60 + n); }

void smpc_command(int c) { while (SMPC(0x63) & 1) ; SMPC(0x63) = 1; SMPC(0x1F) = c; while (SMPC(0x63) & 1) ; }
void pad_pause(int on) {
  pad_off = on;
  if (on) { u32 f = fields; while (asked || fields - f < 2) stream_poll(); }
}
u32 read_pad(void) { return pad_now; }
void set_palette(int bank, const u32 *rgb, int n) {
  volatile u16 *c = (volatile u16 *)(0x25F00000 + bank*1024); int i;
  for (i = 0; i < n; i++) { *c++ = rgb[i] >> 16; *c++ = rgb[i]; }
}
void video_in_front(int on) { VDP2(0xF8) = on ? 0x0201 : 0x0102; VDP2(0x20) = on ? 0x0103 : 0x0203; }
void set_brightness(int b) {
  int v = b >= 32 ? 0 : (b*8 - 256) & 0x1FF;
  if (b <= 0) v = 0x101;                /* -255 */
  VDP2(0x114) = VDP2(0x116) = VDP2(0x118) = v;
}
