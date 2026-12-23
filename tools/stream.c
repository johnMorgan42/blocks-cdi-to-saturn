/* Repack one CD-i video scene for the Saturn.
   stream disc.bin first-sector sector-count seconds(0 = all) out.str [see-through colour]
   With a see-through colour (the intro), that colour is swapped with 0 and the
   pictures before the first music keep their places, over silence.
   Output: one chunk per video frame, each a whole number of 2048-byte sectors:
     u32 'FRAM', u32 time (1/75 s from the scene's start), u16 sectors, u16 music
     blocks, u32 own sector number * 2 (+ 1 on the last chunk), then 2304 bytes per music block (107 ms of
     the original ADPCM), then the original RL7 picture. Numbers are big-endian. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
static void be(u8 *p, unsigned v, int n) { while (n--) { p[n] = v; v >>= 8; } }
int main(int c, char **v) {
  if (c != 6 && c != 7) return 2;
  int key = c == 7 ? atoi(v[6]) : 0;
  FILE *f = fopen(v[1], "rb"), *o = fopen(v[5], "wb"); long first = atol(v[2]), n = atol(v[3]), secs = atol(v[4]);
  if (!f || !o) return 2;
  if (secs && secs*75 < n) n = secs*75;
  u8 *d = malloc(n*2352L); fseek(f, first*2352L, 0); if (fread(d, 2352, n, f) != (size_t)n) return 3;
  static u8 frame[2324*32], out[2048*64], prev[2048*64]; int have = 0, prev_len = 0, frames = 0, slots = 0, maxs = 0; long total = 0, a0 = -1;
  u8 **aud = calloc(n/8 + 4, sizeof *aud); int naud = 0;
  for (long i = 0; i < n; i++) { u8 *s = d + i*2352; if (s[18] & 4) { if (a0 < 0) a0 = key ? i % 8 : i; aud[(i - a0)/8] = s + 24; if ((i-a0) % 8) return 4; naud++; } }
  for (long i = 0; i < n; i++) {
    u8 *s = d + i*2352;
    if (!(s[18] & 2)) continue;
    if (!have) { int z = 1; for (int k = 24; k < 2348 && z; k++) z = !s[k]; if (z) continue; }  /* blank filler between frames */
    memcpy(frame + 2324*have++, s + 24, 2324);
    int p = 0, end = 2324*have, y = 0, x = 0;           /* is the picture complete yet? */
    while (y < 240 && p < end) {
      if (frame[p] < 128) { x++; p++; }
      else { if (p + 1 >= end) break; int k = frame[p+1]; p += 2; if (k) x += k; else { y++; if (x > 384) return 5; x = 0; } }
    }
    if (y < 240) { if (have == 32) return 6; continue; }
    if (prev_len) { fwrite(prev, 1, prev_len, o); total += prev_len/2048; }
    int want = (i - a0)/8 + 1, k = want - slots; if (k < 0) k = 0;
    int q = 20; q = 32;
    for (int j = 0; j < k; j++, q += 2304, slots++) { if (aud[slots]) memcpy(out + q, aud[slots], 2304); else memset(out + q, 0, 2304); }
    if (key) for (int k = 0; k < p; k++) {
      int col = frame[k] & 127, hi = frame[k] & 128;
      frame[k] = hi | (col == key ? 0 : col ? col : key); if (hi) k++;         /* the count is not a colour */
    }
    memcpy(out + q, frame, p); q += p;
    int pad = (q + 2047)/2048; memset(out + q, 0, pad*2048 - q);
    memset(out, 0, 32); memcpy(out, "FRAM", 4); be(out+12, (unsigned)(total*2), 4); be(out+4, i + 1 - a0, 4); be(out+8, pad, 2); be(out+10, k, 2);
    memcpy(prev, out, pad*2048); prev_len = pad*2048; if (pad > maxs) maxs = pad;
    have = 0; frames++;
  }
  prev[15] |= 1; fwrite(prev, 1, prev_len, o); total += prev_len/2048;
  printf("%s: %d frames, %d music blocks, %ld sectors, largest %d, %.1f sectors/s\n", v[5], frames, slots, total, maxs, total*75.0/n);
  return fclose(o);
}
