/* sectors in.iso out.bin : 2048-byte sectors to raw MODE1/2352 with EDC and ECC */
#include <stdio.h>
#include <string.h>
typedef unsigned char u8;
static u8 F[256], B[256]; static unsigned E[256];
static void ecc(u8 *s, int maj, int mn, int mul, int inc, int at) {
  int n = maj*mn;
  for (int m = 0; m < maj; m++) {
    int ix = (m >> 1)*mul + (m & 1); u8 a = 0, b = 0;
    for (int i = 0; i < mn; i++) { u8 t = s[12+ix]; ix += inc; if (ix >= n) ix -= n; a ^= t; b ^= t; a = F[a]; }
    a = B[F[a] ^ b]; s[at+m] = a; s[at+maj+m] = a ^ b;
  }
}
int main(int c, char **v) {
  for (int i = 0; i < 256; i++) { int j = (i << 1) ^ (i & 128 ? 0x11D : 0); unsigned e = i; F[i] = j; B[(i ^ j) & 255] = i; for (int k = 0; k < 8; k++) e = (e >> 1) ^ (e & 1 ? 0xD8018001u : 0); E[i] = e; }
  FILE *f = c == 3 ? fopen(v[1], "rb") : 0, *o = f ? fopen(v[2], "wb") : 0; static u8 s[2352]; int l = 0;
  if (!o) return 2;
#define BCD(x) ((x)/10*16 + (x)%10)
  for (;; l++) {
    memset(s, 0, sizeof s); if (fread(s + 16, 1, 2048, f) != 2048) break;
    int n = l + 150; unsigned e = 0;
    memset(s + 1, 255, 10); s[12] = BCD(n/4500); s[13] = BCD(n/75%60); s[14] = BCD(n%75); s[15] = 1;
    for (int i = 0; i < 2064; i++) e = (e >> 8) ^ E[(e ^ s[i]) & 255];
    for (int i = 0; i < 4; i++) s[2064+i] = e >> 8*i;
    ecc(s, 86, 24, 2, 86, 2076); ecc(s, 52, 43, 86, 88, 2248); fwrite(s, 1, 2352, o);
  }
  return fclose(o);
}
