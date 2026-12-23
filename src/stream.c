#include "hw.h"
#include "stream.h"
stream_stats_t stream_stats;
volatile int stream_flip = -1;
#define UNCACHED(p) ((void *)((u32)(p) | 0x20000000))

/* where each scene sits on the disc: filled in by tools/mkdisc.py */
static volatile const struct { char mark[12]; u32 at[12][2]; } table = { "STREAMTAB", {{0}} };

/* ---- CD block ---- */
#define HIRQ (*(volatile u16 *)0x25890008)
#define CR(n) (*(volatile u16 *)(0x25890018 + 4*(n)))
#define CD_DATA (*(volatile u32 *)0x25818000)
enum { CMOK = 1, DRDY = 2, ESEL = 0x40, EHST = 0x80, EFLS = 0x200 };
static u16 answer[4];
static int cd_wait(int flag) { u32 n; for (n = 0; n < 400000; n++) if (HIRQ & flag) return 1; stream_stats.refused++; return 0; }
static int cd(int a, int b, int c, int d) {
  int i, ok; u32 sr;
  __asm__ volatile ("stc sr,%0" : "=r"(sr)); __asm__ volatile ("ldc %0,sr" :: "r"(sr | 0xF0));
  HIRQ = (u16)~CMOK;
  CR(0) = a; CR(1) = b; CR(2) = c; CR(3) = d;
  ok = cd_wait(CMOK);
  for (i = 0; i < 4; i++) answer[i] = CR(i);
  __asm__ volatile ("ldc %0,sr" :: "r"(sr));
  if ((answer[0] >> 8) == 0xFF) { stream_stats.refused++; ok = 0; }       /* the drive said no: callers try again */
  return ok && !(answer[0] & 0x8000);   /* top bit: busy, ask again later */
}
static int cd_sure(int a, int b, int c, int d) { int n; for (n = 0; n < 50; n++) { if (cd(a, b, c, d)) return 1; for (volatile int w = 0; w < 2000; w++) ; } return 0; }
static void cd_play(u32 fad, u32 count) { cd_sure(0x1080 | fad >> 16, fad, 0x80 | count >> 16, count); }
static void cd_setup(void) {
  static int told;
  cd_sure(0x7500, 0, 0, 0); cd_wait(EFLS);              /* let go of the BIOS's file */
  if (!told) { HIRQ = (u16)~ESEL; cd_sure(0x0400, 0, 0, 0x040F); cd_wait(ESEL); told = 1; }   /* double speed, usual retries */
  cd_sure(0x0600, 0, 0, 0);
  HIRQ = (u16)~ESEL; cd_sure(0x48FC, 0, 0, 0); cd_wait(ESEL);        /* clear all buffers and filters */
  HIRQ = (u16)~ESEL; cd_sure(0x6000, 0, 0, 0); cd_wait(ESEL);        /* 2048-byte sectors */
  HIRQ = (u16)~ESEL; cd_sure(0x4603, 0x00FF, 0, 0); cd_wait(ESEL);   /* filter 0 feeds buffer 0 */
  HIRQ = (u16)~ESEL; cd_sure(0x3000, 0, 0, 0); cd_wait(ESEL);        /* the drive feeds filter 0 */
}
static int cd_waiting(void) { return cd(0x5100, 0, 0, 0) ? answer[3] : 0; }
static int cd_read(u32 *to, int sectors) {
  int n = sectors*64; volatile u32 *d = UNCACHED(to);
  HIRQ = (u16)~(DRDY | EHST);
  if (!cd(0x6300, 0, 0, sectors) || !cd_wait(DRDY)) return 0;
  while (n--) { d[0] = CD_DATA; d[1] = CD_DATA; d[2] = CD_DATA; d[3] = CD_DATA; d[4] = CD_DATA; d[5] = CD_DATA; d[6] = CD_DATA; d[7] = CD_DATA; d += 8; }
  cd_sure(0x0600, 0, 0, 0); cd_wait(EHST);
  return 1;
}

/* ---- second SH-2: unpack pictures ---- */
static struct { volatile u32 job, done; const u8 *src; volatile u32 *dst; } mail __attribute__((aligned(16)));
#define MAIL ((typeof(mail) *)UNCACHED(&mail))
static void unpack_picture(const u8 *p, volatile u32 *d) {
  static u32 line[176];                 /* 384 pixels, and room for a bad run */
  u8 *b = (u8 *)line; int y;
  for (y = 0; y < SCREEN_H; y++, d += 128) {
    int x = 0, i; u32 *s = line + CROP/4;
    for (;;) {
      int v = *p++, n;
      if (v < 128) { if (x < 384) b[x++] = v; continue; }
      v &= 127; n = *p++;
      if (!n || x + n > 384) n = 384 - x;
      i = p[-1];
      if (n >= 8) { u32 w = v | v << 8; w |= w << 16; while (x & 3) { b[x++] = v; n--; } while (n >= 4) { *(u32 *)(b + x) = w; x += 4; n -= 4; } }
      while (n-- > 0) b[x++] = v;
      if (!i) break;
    }
    for (i = 0; i < SCREEN_W/4; i += 4, s += 4) { d[i] = s[0]; d[i+1] = s[1]; d[i+2] = s[2]; d[i+3] = s[3]; }
  }
}
void slave_main(void) {
  u32 did = 0;
  *(volatile u8 *)0xFFFFFE92 = 0x10; *(volatile u8 *)0xFFFFFE92 = 0x01;
  for (;;) {
    volatile int w;
    if (MAIL->job == did) { for (w = 0; w < 20; w++) ; continue; }
    did = MAIL->job;
    *(volatile u8 *)0xFFFFFE92 = 0x10; *(volatile u8 *)0xFFFFFE92 = 0x01;   /* forget old disc data */
    unpack_picture(MAIL->src, MAIL->dst);
    MAIL->done = did;
  }
}

/* ---- sound chip: a looping stereo buffer the music is unpacked into ---- */
#define SOUND(o) (*(volatile u16 *)(0x25B00000 + (o)))
#define RING 32768                      /* samples per side; the chip reports its place in 4096s */
#define LEFT ((volatile u16 *)0x25A10000)
#define RIGHT ((volatile u16 *)0x25A20000)
#define BLOCK 2016                      /* samples in one music block */
static int hist[2][2];
static int volume, volume_to; static u16 volume_time;      /* 0 full .. 255 silent, 3/8 dB each */
static u16 timer(void) { u16 h = *(volatile u8 *)0xFFFFFE12; return h << 8 | *(volatile u8 *)0xFFFFFE13; }
static void set_volume(int v) { volume = v; SOUND(0x0C) = SOUND(0x2C) = v; }
static void glide(void) {               /* about one step a millisecond, so volume changes never click */
  u16 n = (u16)(timer() - volume_time) / 220;
  if (!n) return;
  volume_time += n*220;
  if (volume < volume_to) set_volume(volume + n > volume_to ? volume_to : volume + n);
  else if (volume > volume_to) set_volume(volume - n < volume_to ? volume_to : volume - n);
}
static void sound_off(void) { SOUND(0x20) = 0x0000; SOUND(0x00) = 0x1000; }
static void sound_setup(void) {
  int i;
  for (i = 0; i < 0x400; i += 2) SOUND(i) = 0;
  SOUND(0x400) = 0x020F;                /* 512 KB of sound memory, full volume */
  for (i = 0; i < 2; i++) {
    int s = 0x20*i;
    SOUND(s+2) = 0; SOUND(s+4) = 0; SOUND(s+6) = RING - 1;
    SOUND(s+8) = 31; SOUND(s+10) = 0x3C1F;
    SOUND(s+12) = 0; SOUND(s+14) = 0;
    SOUND(s+16) = 0x7000 | 731;         /* 18900 Hz */
    SOUND(s+20) = 0; SOUND(s+22) = i ? 0xEF00 : 0xFF00;
  }
  for (i = 0; i < RING; i++) LEFT[i] = RIGHT[i] = 0;
}
static void sound_on(void) { SOUND(0x20) = 0x0820 | 2; SOUND(0x00) = 0x1820 | 1; }
static int sound_place(void) { SOUND(0x408) = 0; return SOUND(0x408) >> 7 & 7; }
/* CD-i ADPCM, 4 bits, stereo: 18 groups of 8 units of 28 samples */
static void unpack_music(const u8 *g, u32 at) {
  static const signed char k0[4] = {0,60,115,98}, k1[4] = {0,0,-52,-55};
  int n, u, t;
  for (n = 0; n < 18; n++, g += 128, at += 112) for (u = 0; u < 8; u++) {
    volatile u16 *out = u & 1 ? RIGHT : LEFT; u32 o = at + (u >> 1)*28;
    int p = g[4+u], r = (p & 15) + 16, a = k0[p >> 4 & 3], b = k1[p >> 4 & 3], s0 = hist[u & 1][0], s1 = hist[u & 1][1], up = u & 1 ? 24 : 28;
    const u8 *q = g + 16 + (u >> 1);
    for (t = 0; t < 28; t++, q += 4) {
      int v = (int)((u32)*q << up & 0xF0000000) >> r;
      v += (a*s0 + b*s1 + 32) >> 6;
      if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
      s1 = s0; s0 = v; out[(o + t) & (RING-1)] = v;
    }
    hist[u & 1][0] = s0; hist[u & 1][1] = s1;
  }
}

/* ---- the queue between the disc and the players ---- */
#define BUF ((u8 *)0x00240000)          /* 768 KB of low RAM */
#define SECTORS 384
#define QUEUE 128
typedef struct { u16 at, len, music, last; u32 time; } chunk_t;
static chunk_t q[QUEUE];
static u32 q_in, q_music, q_video, q_out;       /* chunks read, sounded, decoded, released */
static int music_block;
static int head_ready, want, got, place, w_at;
static u32 head[512] __attribute__((aligned(16)));
static u32 base, slip, wrote;           /* in samples: start of this loop, silence added, music written */
static u32 blocks, tick; static int last_place, settling;
static int part;                        /* sector of the scene where the chunk being read starts */
static u32 heard;                       /* when the disc last delivered something */
#ifdef TEST
volatile int stream_fault;              /* tests: 1 loses a sector, 2 stops the drive */
#endif
static int once, scene_at, scene_len, left, going, bank, busy, ready; static u32 ready_time, job_start;

static u32 now(void) { u32 t = (clock60 - tick)*315; return blocks*4096 + (t > 4095 ? 4095 : t); }
static int find_room(int n) {
  int t;
  if (q_in - q_out >= QUEUE - 1) return -1;
  if (q_in == q_out) return w_at + n <= SECTORS ? w_at : 0;
  t = q[q_out % QUEUE].at;
  if (w_at > t) { if (w_at + n <= SECTORS) return w_at; return n < t ? 0 : -1; }
  return w_at + n < t ? w_at : -1;
}
/* A sector went missing or the drive stopped: drop the unfinished chunk and read it again. */
static void reread(void) {
  stream_stats.rereads++; want = head_ready = 0; heard = clock60;
  cd_setup(); left = scene_len - part; cd_play(scene_at + part, left);
}
static void read_disc(void) {
  int n, k;
#ifdef TEST
  if (stream_fault == 1 && cd_waiting()) { static u32 junk[512]; stream_fault = 0; cd_read(junk, 1); }
  if (stream_fault == 2) { stream_fault = 0; cd_sure(0x11FF, 0xFFFF, 0, 0); }
#endif
  if (!left) { if (once) return; if (q_in - q_out > 60) return; cd_play(scene_at, scene_len); left = scene_len; part = 0; heard = clock60; stream_stats.loops++; return; }
  if (head_ready && !want) {            /* a header is waiting for room */
    n = head[2] >> 16; place = find_room(n);
    if (place < 0) { heard = clock60; return; }
    want = n; got = 1;
    { volatile u32 *d = UNCACHED(BUF + place*2048); for (k = 0; k < 512; k++) d[k] = head[k]; }
  }
  if (!want) {
    if (!cd_waiting()) { if (clock60 - heard > 90) reread(); return; }
    if (!cd_read(head, 1)) return;
    heard = clock60; stream_stats.sectors++; left--;
    { volatile u32 *h = UNCACHED(head); for (k = 0; k < 512; k++) head[k] = h[k]; }
    if (head[0] != 0x4652414D || head[3] >> 1 != (u32)part) { reread(); return; }     /* not the chunk that should be here */
    head_ready = 1;
    return;
  }
  if (got < want) {
    k = cd_waiting(); if (!k) { if (clock60 - heard > 90) reread(); return; }
    if (k > want - got) k = want - got;
    if (k > 4) k = 4;
    if (!cd_read((u32 *)(BUF + (place + got)*2048), k)) return;
    heard = clock60; got += k; left -= k; stream_stats.sectors += k;
  }
  if (got >= want) {
    chunk_t *c = &q[q_in % QUEUE];
    c->at = place; c->len = want; c->music = head[2] & 0xFFFF; c->last = head[3] & 1; c->time = base + head[1]*252;
    w_at = place + want; if (w_at >= SECTORS) w_at = 0;
    q_in++; part += want; want = 0; head_ready = 0;
    { static u32 total; total += c->music; if (c->last) { base += total*BLOCK; total = 0; } if (q_in == 1) { total = c->music; if (c->last) total = 0; } }
  }
}
static void play_music(void) {
  int p = sound_place();
  if (settling) {                       /* just started: the chip may still report its old place */
    if (p && clock60 - tick < 10) p = 0; else settling = 0;
  }
  if (p != last_place) { blocks += (p - last_place) & 7; last_place = p; tick = clock60; }
  while (q_music != q_in && !q[q_music % QUEUE].music) q_music++;
  if (q_music == q_in) {
    if ((int)(wrote - blocks*4096) < 4096 + 2*BLOCK) {        /* the disc fell behind: fill with silence */
      int i; for (i = 0; i < BLOCK; i++) LEFT[(wrote + i) & (RING-1)] = RIGHT[(wrote + i) & (RING-1)] = 0;
      wrote += BLOCK;
      if (!once || left) { slip += BLOCK; stream_stats.gaps++; }        /* silence after the end of the intro is no fault */
    }
    return;
  }
  if (wrote + BLOCK > blocks*4096 + RING - 4096) return;
  { chunk_t *c = &q[q_music % QUEUE];
    unpack_music((const u8 *)UNCACHED(BUF + c->at*2048 + 32 + 2304*music_block), wrote); wrote += BLOCK;
    if (++music_block == c->music) { music_block = 0; q_music++; } }
}
static void play_video(void) {
  if (busy && MAIL->done == MAIL->job) { u32 t = clock60 - job_start; busy = 0; ready = 1; if ((int)(t*17) > stream_stats.decode_ms) stream_stats.decode_ms = t*17; }
  if (ready && going == 2 && stream_flip < 0 && (int)(now() - ready_time - slip) >= 0) {
    int late = (int)(now() - ready_time - slip)/19; if (late > stream_stats.behind) stream_stats.behind = late;
    stream_flip = bank; bank ^= 1; ready = 0; stream_stats.shown++;
  }
  if (!busy && !ready && stream_flip < 0 && q_video != q_in) {
    chunk_t *c = &q[q_video % QUEUE];
    while (going == 2 && q_in - q_video > 1 && (int)(now() - q[(q_video+1) % QUEUE].time - slip) >= 0) { q_video++; stream_stats.late++; c = &q[q_video % QUEUE]; }
    ready_time = c->time; q_video++;
    MAIL->src = BUF + c->at*2048 + 32 + 2304*c->music; MAIL->dst = (volatile u32 *)(LAYER1 + 0x20000*bank);
    job_start = clock60; MAIL->job++; busy = 1;
  }
}
void stream_poll(void) {
  if (!stream_stats.playing) return;
  read_disc();
  if (going == 1 && q_in - q_out >= 12) {       /* enough read ahead: start */
    int i;
    for (i = 0; i < 6; i++) { while (q_music != q_in && !q[q_music % QUEUE].music) q_music++; if (q_music == q_in) break;
      { chunk_t *c = &q[q_music % QUEUE]; unpack_music((const u8 *)UNCACHED(BUF + c->at*2048 + 32 + 2304*music_block), wrote); wrote += BLOCK; if (++music_block == c->music) { music_block = 0; q_music++; } } }
    blocks = 0; last_place = 0; tick = clock60; set_volume(140); volume_to = 0; volume_time = timer(); sound_on(); settling = 1; going = 2;
  }
  if (going == 2) { glide(); play_music(); }
  play_video();
  { u32 v = q_video - busy, m = q_music; q_out = (int)(v - m) < 0 ? v : m; }
  if (going == 2) { int ahead = q_in - q_out; if (ahead < stream_stats.lowest) stream_stats.lowest = ahead; }
}
void stream_start(int scene) {
  static const stream_stats_t zero;
  stream_stop(); stream_stats = zero;
  if (!table.at[scene][0]) return;
  once = scene == INTRO; scene_at = table.at[scene][0]; scene_len = table.at[scene][1];
  cd_setup();
  q_in = q_out = q_music = q_video = 0; music_block = head_ready = want = got = w_at = 0;
  base = slip = wrote = blocks = 0; hist[0][0] = hist[0][1] = hist[1][0] = hist[1][1] = 0;
  bank = 1; ready = 0; going = 0; left = scene_len;
  stream_stats.lowest = 999; stream_stats.playing = 1;
  part = 0; heard = clock60;
  cd_play(scene_at, scene_len);
}
void stream_quiet(void) { if (going == 2) volume_to = 255; }
void stream_go(void) { if (stream_stats.playing && !going) going = 1; }
void stream_stop(void) {
  int i;
  if (!stream_stats.playing) return;
  if (going == 2) for (volume_to = 255; volume < 200; ) stream_poll();
  stream_stats.playing = 0; sound_off();
  cd_sure(0x11FF, 0xFFFF, 0, 0);        /* pause the drive */
  while (busy && MAIL->done != MAIL->job) ;
  busy = 0; going = 0;
  while (stream_flip >= 0) ;
  stream_flip = 0; while (stream_flip >= 0) ;
  for (i = 0; i < RING; i++) LEFT[i] = RIGHT[i] = 0;
}
extern void slave_start(void);
void stream_boot(void) {
  volatile int w;
  *(volatile u8 *)0xFFFFFE16 = 2;       /* free-running timer: clock/128, about 220 counts a millisecond */
  smpc_command(0x07);                           /* sound CPU off: the SH-2 drives the sound chip itself */
  sound_setup();
  smpc_command(0x03); for (w = 0; w < 20000; w++) ;
  MAIL->job = MAIL->done = 0;
  *(volatile u32 *)0x26000250 = (u32)slave_start;       /* the BIOS sends the second SH-2 here */
  smpc_command(0x02);
}
