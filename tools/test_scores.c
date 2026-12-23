/* Runs the score tables and saving against an imitation of the BIOS save library. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
static void *lib_now; static void fake_init(void *a, void *b, void *c);
static void (*init_at)(void *, void *, void *) = fake_init;
#define HOST_TEST
#include "../src/scores.c"
static u8 disk[4096]; static u32 blocks = 99; static dir_t dd; static int have, fault, writes, pads, resets;
static int st(int d, u32 n, room_t *r) { (void)d; (void)n; memset(r, 0, sizeof *r); r->free_blocks = blocks; return fault == 2 ? 2 : 0; }
static int wr(int d, dir_t *e, const void *p, int m) { (void)d; (void)m; writes++; if (fault == 4) return 4; dd = *e; memcpy(disk, p, e->size); have = 1; return 0; }
static int rd(int d, const char *f, void *p) { (void)d; (void)f; if (fault == 8) return 8; memcpy(p, disk, dd.size); return 0; }
static int dr(int d, const char *f, int n, dir_t *e) { (void)d; (void)n; if (strlen(f) > 11) abort(); if (!have) return 0; *e = dd; return 1; }
static int vf(int d, const char *f, const void *p) { (void)d; (void)f; return memcmp(disk, p, dd.size) ? 7 : 0; }
static bup_t fake = {0, 0, 0, st, wr, rd, 0, dr, vf};
static void fake_init(void *a, void *b, void *c) { (void)a; (void)b; ((u16 *)c)[0] = fault != 1; lib_now = &fake; if (!pads || !resets) abort(); }
void pad_pause(int on) { pads = on; } void smpc_command(int c) { resets = c == 0x19; }
static void boot(void) { memset(scores, 0, sizeof scores); not_ours = 0; memset(&file, 0, sizeof file); scores_load(); }
static int bad; static void ck(int ok, const char *s) { printf("%s %s\n", ok ? "pass" : "FAIL", s); bad |= !ok; }
int main(void) {
  boot(); ck(!scores[0][0].score, "no file: empty tables"); ck(scores_insert(0, 0, 0) == -1, "a score of 0 is not kept");
  srand(5); for (int i = 0; i < 500; i++) { int s = 1 + rand() % 3000, t = i % 3, at = scores_insert(t, s, i % 10); if (at >= 0) sprintf(scores[t][at].name, "P%d", s); }
  int ok = 1; for (int t = 0; t < 3; t++) for (int i = 0; i < 8; i++) { ok &= scores[t][i].score == (u32)atoi(scores[t][i].name + 1); if (i) ok &= scores[t][i-1].score >= scores[t][i].score; } ck(ok, "500 scores: order right, names stay with scores");
  ck(scores_insert(0, scores[0][7].score, 1) == -1, "a tie with last place is not kept");
  score_t keep[3][8]; memcpy(keep, scores, sizeof keep); ck(!scores_save(), "save"); boot(); ck(!memcmp(keep, scores, sizeof keep), "saved and loaded back the same");
  ck(!pads && !resets, "pad and reset button back on");
  disk[100] ^= 4; boot(); ck(!scores[0][0].score, "damaged file: empty tables"); ck(!scores_save() , "damaged file can be replaced");
  memcpy(scores, keep, sizeof keep); scores_save(); ((save_t *)disk)->version = 3; writes = 0; boot(); ck(scores_save() && !writes, "newer version left alone");
  ((save_t *)disk)->version = 2; dd.size = 999; boot(); ck(scores_save() && !writes, "different size left alone"); dd.size = sizeof(save_t);
  /* a file from the version before Marathon */
  memcpy(scores, keep, sizeof keep); memset(scores[2], 0, sizeof scores[2]); not_ours = 0; scores_save();
  { save_t *o = (save_t *)disk; dd.size = OLD_SIZE; o->version = 1; memcpy(&file, disk, OLD_SIZE); o->sum = checksum(OLD_SIZE); }
  boot(); ck(!memcmp(keep, scores, 2 * sizeof keep[0]) && !scores[2][0].score, "older file: both tables kept, Marathon empty");
  blocks = 2; writes = 0; ck(scores_save() && !writes, "older file kept if the bigger one would not fit"); blocks = 99;
  scores_insert(2, 777, 12); ck(!scores_save() && dd.size == sizeof(save_t), "older file replaced"); boot(); ck(!memcmp(keep, scores, 2 * sizeof keep[0]) && scores[2][0].score == 777, "all three tables load back");
  boot(); int f[] = {1, 2, 4}; for (int i = 0; i < 3; i++) { fault = f[i]; const char *w = scores_save(); ck(!!w, w ? w : "no message"); }
  puts(bad ? "FAILED" : "ALL PASS"); return bad;
}
