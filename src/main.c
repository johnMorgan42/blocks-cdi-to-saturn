/* Tetris for the Sega Saturn, rebuilt from the Philips CD-i version. */
#include "hw.h"
#include "stream.h"
#include "rules.h"
#include "modern.h"
#include "assets.h"
#include "font.h"
#include "scores.h"
extern const u8 assets[];                /* starts with its own table; see tools/assets.py */
#define asset_tab ((const struct { u32 off, size; } *)assets)
#define ASSET(n) (assets + asset_tab[n].off)
#define LOW ((u8 *)0x00200000)          /* the slower 1 MB of RAM: unpacked pictures */
static u8 *const back = LOW;            /* current background, 24-byte header then 384x240 */
static u8 *const work = LOW + 0x20000;
#define BACK(x,y) back[24 + (y)*384 + (x) + CROP]
static u8 tile[8][64], digit[10][48];
static u32 pal[256];
static rules_t classic; static modern_t modern;
static int mode, is_modern, start_level, start_height, show_next = 1;
static u32 last_seed; static int last_height;
static int well_x, well_y;              /* on screen */
static u8 shown[20][10];                /* what each cell of the well shows now */
static u32 pad, pressed, classic_presses;
#define EMPTY 0
#define GHOST 0x40
#define FLASH 0x20

/* ---- unpacking the disc's own formats ---- */
static void unpack(int n, u8 *o) {
  const u8 *p = ASSET(n); const u8 *s; u8 *end = o + asset_tab[n].size;
  while (o < end) {
    u32 b = *p++, k = b >> 4, c, d;
    if (k < 2) { c = (b & 31) + 1; while (c--) *o++ = *p++; continue; }
    if (k == 2) { c = (b & 15) + 1; while (c--) *o++ = 0; continue; }
    if (k == 3) { c = (b & 15) + 3; d = *p++; while (c--) *o++ = d; continue; }
    if (k < 8) { c = (b & 7) + 2; d = (b >> 3 & 7) + 1; }
    else if (k == 8 || k == 14) { b = b << 8 | *p++; c = (b & 63) + 3; d = (b >> 6 & 63) + (k == 8); }
    else if (k == 9) { b = b << 8 | *p++; c = (b & 3) + 3; d = (b >> 2 & 1023) + 1; }
    else if (k == 10) { c = p[0] << 8 | p[1]; p += 2; d = (b & 15) + 1; }
    else if (k == 11 || k == 15) { b = b << 16 | p[0] << 8 | p[1]; p += 2; c = (b & 1023) + 4; d = (b >> 10 & 1023) + (k == 11); }
    else { c = (b & 3) + 2; d = b >> 2 & 7; }
    s = o - d;
    if (k >= 12) while (c--) *o++ = *--s; else while (c--) *o++ = *s++;
  }
}
/* run-length picture: draw w x h at x,y of a 384-wide layer cropped to the screen */
static void draw_runs(const u8 *p, volatile u8 *layer, int x0, int y, int w, int h, int clear) {
  for (; h--; y++) {
    int x = 0, n;
    do {                                /* every line ends with a fill-to-end mark (count 0) */
      int v = *p++, a;
      n = 1;
      if (v & 128) { v &= 127; n = *p++; }
      for (a = x; a < (n ? x + n : w) && a < w; a++) if ((v || !clear) && x0 + a >= 0 && x0 + a < SCREEN_W) layer[y*512 + x0 + a] = v;
      x += n;
    } while (n);
  }
}
static void load_palette(int bank, int n) { int i; const u32 *s = (const u32 *)ASSET(n); if (!bank) for (i = 0; i < 256; i++) pal[i] = s[i]; set_palette(bank, s, 256); }
static int nearest(int r, int g, int b, int from, int to) {
  int i, best = from, bd = 0x7fffffff;
  for (i = from; i < to; i++) {
    int x = (int)(pal[i] & 255) - r, y = (int)(pal[i] >> 8 & 255) - g, z = (int)(pal[i] >> 16 & 255) - b, d = x*x + y*y + z*z;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}
static void show_back(void) {
  int x, y;
  for (y = 0; y < SCREEN_H; y++) {
    volatile u32 *d = (volatile u32 *)(LAYER0 + y*512); const u8 *s = &BACK(0, y);
    for (x = 0; x < SCREEN_W/4; x++, s += 4) *d++ = s[0] << 24 | s[1] << 16 | s[2] << 8 | s[3];
  }
}
static void put(const u8 *s, int x, int y, int w, int h) {
  int i, j; volatile u8 *d = LAYER0 + y*512 + x;
  for (j = 0; j < h; j++, d += 512) for (i = 0; i < w; i++) d[i] = *s++;
}
static void fill(int x, int y, int w, int h, int c) {
  int i, j; volatile u8 *d = LAYER0 + y*512 + x;
  for (j = 0; j < h; j++, d += 512) for (i = 0; i < w; i++) d[i] = c;
}
static void restore(int x, int y, int w, int h) {
  int i, j; volatile u8 *d = LAYER0 + y*512 + x;
  for (j = 0; j < h; j++, d += 512) for (i = 0; i < w; i++) d[i] = BACK(x+i, y+j);
}
static void text(const char *s, int x, int y, int c, int size) {
  int r, k;
  for (; *s; s++, x += 6*size) for (r = 0; r < 7; r++) for (k = 0; k < 5; k++)
    if (font[*s - ' '][r] >> (4-k) & 1) fill(x + k*size, y + r*size, size, size, c);
}
static void fade(int to) {
  static int now; if (!to) stream_quiet(); int step = to > now ? 2 : -2;
  while (now != to) { now += step; wait_60ths(1); set_brightness(now); }
}
static void poll(void) { u32 p = read_pad(); pressed = p & ~pad; pad = p; }
static void check_reset(void) {           /* A+B+C+Start: back to the menu */
  if ((pad & (B_A|B_B|B_C|B_START)) == (B_A|B_B|B_C|B_START)) { classic.over = modern.over = 2; }
}

/* ---- the well ---- */
static int black, grey, white;
static void draw_cell(int r, int c, int v) {
  int x = well_x + 8*c, y = well_y + 8*r;
  if (v == EMPTY) restore(x, y, 8, 8);
  else if (v == FLASH) fill(x, y, 8, 8, 0x6F);
  else if (v == GHOST) { restore(x, y, 8, 8); fill(x+1, y+1, 6, 1, grey); fill(x+1, y+6, 6, 1, grey); fill(x+1, y+2, 1, 4, grey); fill(x+6, y+2, 1, 4, grey); }
  else put(tile[v-1], x, y, 8, 8);
}
static void show_well(int with_piece, unsigned flash_rows) {
  int r, c, ghost = 0;
  static u8 want[20][10];
  for (r = 0; r < 20; r++) for (c = 0; c < 10; c++) want[r][c] = is_modern ? modern.board[r+HIDDEN][c] : classic.board[r][c];
  if (with_piece) {
    if (is_modern) ghost = modern_ghost_y(&modern);
    for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) {
      if (is_modern) {
        if (!modern_cell(modern.type, modern.rot, r, c)) continue;
        if (ghost + r >= HIDDEN && !want[ghost+r-HIDDEN][modern.x+c]) want[ghost+r-HIDDEN][modern.x+c] = GHOST;
      } else if (rules_cell(classic.type, classic.rot, r, c) && classic.y + r >= 0) want[classic.y+r][classic.x+c] = classic.type + 1;
    }
    if (is_modern) for (r = 0; r < 4; r++) for (c = 0; c < 4; c++)
      if (modern_cell(modern.type, modern.rot, r, c) && modern.y + r >= HIDDEN) want[modern.y+r-HIDDEN][modern.x+c] = modern.type + 1;
  }
  for (r = 0; r < 20; r++) for (c = 0; c < 10; c++) {
    if (flash_rows >> r & 1) want[r][c] = FLASH;
    if (want[r][c] != shown[r][c]) { draw_cell(r, c, want[r][c]); shown[r][c] = want[r][c]; }
  }
}
static void number(int v, int x, int y, int n, int step) {
  int i;
  for (i = n - 1; i >= 0; i--, v /= 10) put(digit[v % 10], x + i*step, y, 6, 8);
}
static void small_piece(int type, int x, int y) {
  int r, c, top = is_modern ? (type == 1) : (type != 0);
  for (r = 0; r < 2; r++) for (c = 0; c < 4; c++)
    if (is_modern ? modern_cell(type, 0, r + top, c) : rules_cell(type, 0, r + top, c)) put(tile[type], x + 8*c, y + 8*r, 8, 8);
}
static int seen_score, seen_go, seen_lines, seen_next, seen_hold;
static void frame(int x, int y, int h, int c) { fill(x, y, 42, 1, c); fill(x, y+h-1, 42, 1, c); fill(x, y, 1, h, c); fill(x+41, y, 1, h, c); }
static void side_panel(int x, int y, int h, const char *title) {
  fill(x, y, 42, h, black);
  frame(x, y, h, grey);
  text(title, x + 9, y + 4, grey, 1);
}
#define LEFT_X (well_x - 58)
#define RIGHT_X (well_x + 96)
static void show_numbers(void) {
  int score = is_modern ? modern.score : classic.score, lines = is_modern ? modern.lines : classic.lines, i;
  if (score != seen_score) {
    if (score < 100000) number(score, well_x + 40, well_y + 165, 5, 8);
    else number(score, well_x + 38, well_y + 165, 7, 6);
    seen_score = score;
  }
  if (lines != seen_lines) { number(lines, well_x + 40, well_y + 175, lines > 999 ? 4 : 3, 8); seen_lines = lines; }
  if (is_modern) {
    if ((modern.endless || modern.level < 9) && modern.to_go != seen_go) { number(modern.to_go > 0 ? modern.to_go : 0, LEFT_X + 23, well_y + 56, 2, 8); seen_go = modern.to_go; }
    int all = modern.next[0] | modern.next[1] << 4 | modern.next[2] << 8, hold = modern.hold | modern.held << 4;
    if (show_next && all != seen_next) {
      fill(RIGHT_X + 2, well_y + 14, 38, 72, black);
      for (i = 0; i < 3; i++) small_piece(modern.next[i], RIGHT_X + 5 + (modern.next[i] > 1 ? 4 : 0), well_y + 17 + 23*i);
      seen_next = all;
    }
    if (hold != seen_hold) {
      fill(LEFT_X + 2, well_y + 14, 38, 20, black);
      if (modern.hold >= 0) small_piece(modern.hold, LEFT_X + 5 + (modern.hold > 1 ? 4 : 0), well_y + 16);
      if (modern.held) for (i = 0; i < 20; i += 2) fill(LEFT_X + 2, well_y + 14 + i, 38, 1, black);
      seen_hold = hold;
    }
  } else if (show_next && classic.next != seen_next) {
    static const u8 nudge[7] = {2,0,1,1,1,1,1};
    restore(well_x + 44, well_y + 185, 32, 16);
    small_piece(classic.next, well_x + 44 + 8*nudge[classic.next], well_y + 185);
    seen_next = classic.next;
  }
}
static u32 note_until, glow_until;
static void clear_note(void) { if (note_until) { restore(LEFT_X, well_y + 72, 42, 40); note_until = 0; } }
static void redraw(void) {
  int r, c;
  show_back();
  for (r = 0; r < 20; r++) for (c = 0; c < 10; c++) shown[r][c] = EMPTY;
  seen_go = seen_score = seen_lines = seen_next = seen_hold = -99; note_until = glow_until = 0;
  if (is_modern) {
    side_panel(LEFT_X, well_y, 36, "HOLD"); side_panel(LEFT_X, well_y + 39, 30, "");
    text("LV", LEFT_X + 5, well_y + 45, grey, 1); number(modern.level + 1, LEFT_X + 23, well_y + 45, 2, 8);
    if (modern.endless || modern.level < 9) text("GO", LEFT_X + 5, well_y + 56, grey, 1);
    if (show_next) side_panel(RIGHT_X, well_y, 88, "NEXT");
    fill(well_x - 2, well_y + 184, 32, 9, black);       /* the panel's own NEXT label is not used here */
  }
  show_numbers();
}
static void show_scene(int level) {
  int i;
  if (level > 9) level = 9;
  fade(0);
  stream_stop();
  if (mode == MARATHON) { stream_start(level); unpack(A_BG0 + 5*level, work); goto draw; }      /* a scene, not a level: no card */
  /* the original's level card */
  unpack(A_LEVELBG, back); load_palette(0, A_LEVELPAL);
  for (i = 0; i < 0x20000; i += 4) *(volatile u32 *)(LAYER1 + i) = 0;
  show_back();
  { u8 *p = work; int x, y, w, h; unpack(A_LEVELNUM0 + level, p);
    x = (p[6] << 8 | p[7]) - CROP; y = p[8] << 8 | p[9]; w = p[10] << 8 | p[11]; h = p[12] << 8 | p[13];
    { int a, b; for (b = 0; b < h; b++) for (a = 0; a < w; a++) if (p[24 + b*w + a]) LAYER0[(y+b)*512 + x + a] = p[24 + b*w + a]; } }
  stream_start(level);                  /* reads ahead behind the level card */
  fade(32);
  { u32 until = clock60 + 50; unpack(A_BG0 + 5*level, work); wait_until(until); }
  fade(0);
draw:
  for (i = 0; i < 92184; i += 4) *(u32 *)(back + i) = *(u32 *)(work + i);
  draw_runs(ASSET(A_VID0 + 5*level), LAYER1, -CROP, 0, 384, 240, 0);
  load_palette(0, A_BGPAL0 + 5*level); load_palette(1, A_VPAL0 + 5*level);
  { u8 p[8]; unpack(A_POS0 + 5*level, p); well_x = (p[0] << 8 | p[1]) - CROP; well_y = p[2] << 8 | p[3]; }
  /* blocks and digits only use colours 0x60 up, which every scene shares */
  black = 0x6F; grey = nearest(150,150,150,0x60,0x80); white = nearest(255,255,255,0x60,0x80);
  redraw();
  stream_go();
}
static void flash(unsigned rows, int times, int half) {
  while (times--) { show_well(0, rows); wait_60ths(half); show_well(0, 0); wait_60ths(half); }
}
void on_clear(rules_t *g, unsigned rows) { (void)g; flash(rows, 8, 3); }
void on_level(rules_t *g) { show_scene(g->level); show_well(0, 0); show_numbers(); fade(32); }
void on_drop_row(rules_t *g) { if (g->y & 1) { show_well(1, 0); wait_60ths(1); } }
void on_modern_clear(modern_t *g, unsigned rows) { show_numbers(); (void)g; flash(rows >> HIDDEN, 2, 5); }
void on_modern_level(modern_t *g) {
  if (g->endless) {                     /* Marathon stays where it is: only the level panel lights up */
    number(g->level + 1, LEFT_X + 23, well_y + 45, 2, 8); frame(LEFT_X, well_y + 39, 30, white); glow_until = clock60 + 90;
    return;
  }
  show_scene(g->level); show_well(0, 0); show_numbers(); fade(32); }
void on_modern_land(modern_t *g) {
  static const char *const name[5] = {"", "SINGLE", "DOUBLE", "TRIPLE", "TETRIS"};
  int y = well_y + 76;
  if (!g->last_spin && g->last_lines < 2 && g->combo < 1) return;
  clear_note();
  fill(LEFT_X, y - 4, 42, 40, black);
  if (g->last_spin) { text(g->last_spin == 1 ? "T-MINI" : "T-SPIN", LEFT_X + 3, y, white, 1); y += 9; }
  if (g->last_lines) { text(name[g->last_lines], LEFT_X + 3, y, white, 1); y += 9; }
  if (g->last_b2b) { text("B-TO-B", LEFT_X + 3, y, white, 1); y += 9; }
  if (g->combo > 0 && y < well_y + 76 + 27) { char s[7] = "CMB   "; int n = g->combo; if (n > 9) { s[4] = '0' + n/10%10; } s[5] = '0' + n%10; text(s, LEFT_X + 3, y, white, 1); }
  note_until = clock60 + 90;
}
/* streaming figures, for fault reports: press L or R while paused */
static void show_figures(void) {
  static const char *const name[8] = {"SHOWN","LATE","GAPS","LOWEST","REFUSED","BEHIND","REREAD","LOOPS"};
  int v[8], i, k; char s[6];
  v[0] = stream_stats.shown; v[1] = stream_stats.late; v[2] = stream_stats.gaps; v[3] = stream_stats.lowest; v[4] = stream_stats.refused; v[5] = stream_stats.behind; v[6] = stream_stats.rereads; v[7] = stream_stats.loops;
  fill(84 - CROP, 160, 216, 46, 0x6F); s[5] = 0;
  for (i = 0; i < 8; i++) { int n = v[i], x = 74 + 104*(i & 1), y = 164 + 10*(i >> 1); for (k = 4; k >= 0; k--, n /= 10) s[k] = '0' + n % 10; text(name[i], x, y, grey, 1); text(s, x + 48, y, white, 1); }
}
static void pause(void) {
  static u8 art[243]; int r, c;
  unpack(A_PAUSED, art);
  fill(84 - CROP, 84, 216, 72, 0x6F);
  for (r = 0; r < 9; r++) for (c = 0; c < 27; c++) if (art[r*27 + c]) put(tile[0], 84 - CROP + 8*c, 84 + 8*r, 8, 8);
  do { wait_60ths(1); poll(); check_reset(); if (pressed & (B_L|B_R)) show_figures(); } while (!(pressed & (B_START|B_A|B_B|B_C)) && !classic.over && !modern.over);
  pressed = 0;
  redraw(); show_well(1, 0);
}
static void game_over(void) {
  int r, c;
  show_numbers(); wait_60ths(16);
  for (r = 0; r < 10; r++) {
    for (c = 0; c < 10; c++) { draw_cell(r, c, 1); draw_cell(19-r, c, 1); }
    wait_60ths(2);
  }
  wait_60ths(60); poll();               /* a last hurried press must not skip the final score */
  do { wait_60ths(1); poll(); } while (!(pressed & (B_START|B_A|B_B|B_C)));
  fade(0);
}
#ifdef TEST                             /* test builds only: Y completes four rows and brings the next level near */
extern volatile u32 fields;
static void test_keys(void) {
  int r, c, i; u32 v; char s[9]; s[8] = 0;
  for (v = clock60, i = 7; i >= 0; i--, v /= 10) s[i] = '0' + v % 10;
  fill(0, 0, 50, 24, 0x6F); text(s, 1, 1, white, 1);
  for (v = fields, i = 7; i >= 0; i--, v /= 10) s[i] = '0' + v % 10;
  text(s, 1, 9, white, 1);
  { static u32 steps; v = ++steps; } for (i = 7; i >= 0; i--, v /= 10) s[i] = '0' + v % 10;
  text(s, 1, 17, white, 1);
  if (!(pressed & B_Y)) return;
  pressed &= ~B_Y;
  for (r = 16; r < 20; r++) for (c = 0; c < 10; c++) if (is_modern) modern.board[r+HIDDEN][c] = 1 + c % 7; else classic.board[r][c] = 1 + c % 7;
  if (is_modern) { modern.to_go = 4; if (modern.level > 5) modern.score = 123456; }
  else { static const u8 at[10] = {11,21,31,41,51,61,75,90,105,200}; classic.lines = at[classic.level] - 4; }
}
#else
#define test_keys()
#endif
/* 1 when a game was finished, 0 when it was abandoned */
static int play(int same) {
  u32 t, seed = same ? last_seed : (clock60 & 0xffff) | 1; int height = same ? last_height : start_height;
  last_seed = seed; last_height = height;
  classic.over = modern.over = 0;
  if (is_modern) { modern_start(&modern, seed, mode == MARATHON ? 0 : start_level, height); modern.endless = mode == MARATHON; } else rules_start(&classic, seed, start_level, height, show_next);
  show_scene(start_level); show_well(1, 0); fade(32);
  poll(); pressed = classic_presses = 0; t = clock60;
  if (is_modern) {
    while (!modern.over) {
      t++; wait_until(t);
      if ((int)(clock60 - t) > 4) t = clock60;          /* after an animation, do not rush to catch up */
      show_well(1, 0); show_numbers();
      if (glow_until && (int)(clock60 - glow_until) > 0) { frame(LEFT_X, well_y + 39, 30, grey); glow_until = 0; }
      if (note_until && (int)(clock60 - note_until) > 0) clear_note();
      poll(); check_reset(); test_keys();
      if (modern.over) break;
      if (pressed & B_START) { pause(); t = clock60; continue; }
      modern_step(&modern, !!(pad & B_LEFT), !!(pad & B_RIGHT), !!(pad & B_DOWN), !!(pressed & (B_B|B_C)), !!(pressed & B_A),
                  !!(pressed & (B_L|B_R|B_X|B_Y|B_Z)), !!(pressed & B_UP));
    }
    if (modern.over == 2) { fade(0); return 0; }
  } else {
    while (!classic.over) {
      int dx;
      /* one tick is two 60ths; button presses in either half count */
      t++; wait_until(t); poll(); classic_presses |= pressed; check_reset();
      t++; wait_until(t);
      if ((int)(clock60 - t) > 4) t = clock60;
      show_well(1, 0); show_numbers();
      poll(); classic_presses |= pressed; check_reset(); test_keys();
      if (classic.over) break;
      if (classic_presses & B_START) { pause(); classic_presses = 0; t = clock60; continue; }
      dx = !!(pad & B_RIGHT) - !!(pad & B_LEFT);
      rules_step(&classic, dx, !!(classic_presses & (B_A|B_C)), !!(classic_presses & B_B));
      classic_presses = 0;
    }
    if (classic.over == 2) { fade(0); return 0; }
  }
  game_over();
  return 1;
}

/* ---- high scores, on the original's own screen ---- */
static u8 lettering[9620];              /* the original's font: 91 widths, 91 places, then the shapes */
#define HALF(n) (lettering[n] | lettering[(n)+1] << 8)
enum { BLUE = 0x46, SHADOW = 0x47, ORANGE = 0x4D };     /* in the high score palette */
static int words_width(const char *s) { int w = 0; for (; *s; s++) w += HALF(8 + 2*(*s - ' ')) + 2; return w ? w - 2 : 0; }
static void words(const char *s, int x, int y, int c) {         /* y is the line the letters stand on */
  int pass, i, j;
  for (; *s; s++) {
    int k = *s - ' ', w = HALF(8 + 2*k); const u8 *g = lettering + 372 + 2*HALF(190 + 2*k);
    for (pass = 1; pass >= 0; pass--) for (j = 0; j < 16; j++) for (i = 0; i < w; i++)
      if (g[j*w + i]) LAYER0[(y - 12 + j + pass)*512 + x - CROP + i + pass] = pass ? SHADOW : c;
    x += w + 2;
  }
}
static void words_right(const char *s, int right, int y, int c) { words(s, right - words_width(s), y, c); }
static void words_centre(const char *s, int y, int c) { words(s, 192 - words_width(s)/2, y, c); }
static const char *decimal(u32 v) { static char s[11]; int i = 10; do s[--i] = '0' + v % 10; while (v /= 10); return s + i; }
static void score_line(int table, int i, int c) {
  const score_t *e = &scores[table][i]; int y = 64 + 17*i;
  restore(0, y - 12, SCREEN_W, 17);
  words(decimal(i + 1), 40 - words_width(decimal(i + 1)), y, c); words(":", 43, y, c);
  if (!e->score) return;
  words(e->name, 63, y, c);
  words_right(decimal(e->level + (table != CLASSIC)), table != CLASSIC ? 256 : 271, y, c);
  words_right(decimal(e->score), 345, y, c);
}
static void score_screen(int table, int lit) {
  int i;
  show_back();
  for (i = 0; i < SCORES; i++) score_line(table, i, i == lit ? ORANGE : BLUE);
}
static void prompt(const char *s) { restore(0, 208, SCREEN_W, 20); words_centre(s, 222, ORANGE); }
static void middle(const char *s, int c) { restore(0, 186, SCREEN_W, 22); words_centre(s, 202, c); }
/* The letters slide past a fixed middle, going round: A to Z, space, DEL, END. */
enum { K_SPACE = 26, K_DEL, K_END, KEYS };
static void letters(int at) {
  int i;
  restore(0, 186, SCREEN_W, 22);
  for (i = -5; i <= 5; i++) {
    int k = (at + i + KEYS) % KEYS, x = 192 + 26*i;
    if (k < K_SPACE) { char s[2] = {'A' + k, 0}; words(s, x - words_width(s)/2, 202, i ? BLUE : ORANGE); }
    else {
      int art = (k == K_SPACE ? A_SPC : k == K_DEL ? A_DEL : A_END) + !i; u8 *p = work;
      unpack(art, p); draw_runs(p + 24, LAYER0, x - 9 - CROP, 191, p[10] << 8 | p[11], p[12] << 8 | p[13], 1);
    }
  }
}
static void enter_name(int table, int row) {
  static char last[NAME_LEN + 1] = "NO NAME";           /* leaving it blank repeats the last name, as the original did */
  char *name = scores[table][row].name; int at = 0, n = 0, held = 0, i;
  prompt("ENTER YOUR NAME"); letters(at);
  for (;;) {
    int dir, key = -1;
    wait_60ths(1); poll();
    dir = !!(pad & B_RIGHT) - !!(pad & B_LEFT);
    held = dir ? held + 1 : 0;
    if (dir && (held == 1 || (held > 18 && held % 5 == 0))) { at = (at + dir + KEYS) % KEYS; letters(at); }
    if (pressed & (B_A|B_C)) key = at;
    if (pressed & B_B) key = K_DEL;
    if (pressed & B_START) key = K_END;
    if (key < 0) continue;
    if (key == K_END) break;
    if (key == K_DEL) { if (!n) continue; name[--n] = 0; }
    else { if (n == NAME_LEN) continue; name[n++] = key == K_SPACE ? ' ' : 'A' + key; name[n] = 0; }
    if (n == NAME_LEN) { at = K_END; letters(at); }
    score_line(table, row, ORANGE);
  }
  for (i = 0; i < n && name[i] == ' '; i++) ;
  if (i == n) for (i = 0; i <= NAME_LEN; i++) name[i] = last[i];
  else for (i = 0; i <= NAME_LEN; i++) last[i] = name[i];
  score_line(table, row, ORANGE);
}
/* After a game, or from the menu with score -1: then L and R swap between the two tables. */
static void high_scores(int table, int score, int level) {
  static const char *const title[MODES] = {"CLASSIC MODE", "MODERN MODE", "MARATHON MODE"};
  int row = score > 0 ? scores_insert(table, score, level) : -1;
  unpack(A_SCOREBG, back); load_palette(0, A_SCOREPAL); load_palette(1, A_SCOREPAL);
  score_screen(table, row);
  stream_start(SCORE_MUSIC); stream_go();
  if (row >= 0) prompt("ENTER YOUR NAME"); else prompt("PRESS ANY BUTTON");
  if (row < 0 && score >= 0) { char s[24] = "YOUR SCORE  "; const char *d = decimal(score); int i = 12; while ((s[i] = *d++)) i++; middle(s, BLUE); }
  else if (row < 0) middle(title[table], BLUE);
  fade(32); poll();
  if (row >= 0) {
    const char *trouble;
    enter_name(table, row);
    prompt("SAVING");
    trouble = scores_save();
    middle(trouble ? trouble : title[table], trouble ? ORANGE : BLUE);
    prompt("PRESS ANY BUTTON"); poll();
  }
  for (;;) {
    wait_60ths(1); poll();
    if (score < 0 && (pressed & (B_L|B_R|B_LEFT|B_RIGHT))) { table = (table + (pressed & (B_R|B_RIGHT) ? 1 : MODES-1)) % MODES; score_screen(table, -1); middle(title[table], BLUE); prompt("PRESS ANY BUTTON"); }
    if (pressed & (B_START|B_A|B_B|B_C)) break;
  }
  fade(0); stream_stop();
}

/* ---- the original's stone menu ---- */
static short button[21][5];
static void ring(int n, int asset) {
  u8 *p = work; unpack(asset, p);
  draw_runs(p + 24, LAYER0, button[n][0] + 2 - CROP, button[n][1] + 2, p[10] << 8 | p[11], p[12] << 8 | p[13], 1);
}
static void draw_menu(int focus) {
  static const u8 heights[6] = {0,2,4,7,10,13}; int i, w, x, y;
  show_back();
  ring(5 + start_level, A_HILITE);
  for (i = 0; i < 6; i++) if (heights[i] == start_height) ring(15 + i, A_HILITE);
  ring(show_next ? 3 : 4, A_HINEXT);
  if (focus < 2) ring(focus, A_HIPLAY);
  { static const char *const name[MODES] = {"CLASSIC", "MODERN", "MARATHON"};
    int pale = nearest(255,255,255,0,256), dark = nearest(0,0,0,0,256);
    text(name[mode], 9, 19, dark, 2); text(name[mode], 8, 18, pale, 2);
    text("L/R TO CHANGE", 9, 37, dark, 1); text("L/R TO CHANGE", 8, 36, pale, 1);
    text("Y: SCORES", 279, 23, dark, 1); text("Y: SCORES", 278, 22, pale, 1);
    if (mode == MARATHON) { text("0-9: SCENE", 279, 34, dark, 1); text("0-9: SCENE", 278, 33, pale, 1); } }
  /* the pointer from the original marks the button the pad is on */
  { u8 *p = work; unpack(A_POINTER, p); w = p[10] << 8 | p[11];
    x = (button[focus][0] + button[focus][2])/2 - CROP; y = (button[focus][1] + button[focus][3])/2;
    draw_runs(p + 24, LAYER0, x, y, w, p[12] << 8 | p[13], 1); }
}
enum { NEW_GAME, SAME_GAME, SHOW_SCORES };
static int menu(void) {
  static const u8 heights[6] = {0,2,4,7,10,13}; static int focus; int i;
  unpack(A_MENU, back); load_palette(0, A_MENUPAL);
  { u8 *p = work; unpack(A_BUTTONS, p); for (i = 0; i < 105; i++) ((short *)button)[i] = p[2 + 2*i] << 8 | p[3 + 2*i]; }
  draw_menu(focus); fade(32); poll();
  for (;;) {
    int dx, dy, best = -1, score = 1 << 30;
    wait_60ths(1); poll();
    dx = !!(pressed & B_RIGHT) - !!(pressed & B_LEFT); dy = !!(pressed & B_DOWN) - !!(pressed & B_UP);
    if (pressed & B_Y) return SHOW_SCORES;
    if (pressed & (B_L|B_R|B_X|B_Z)) { mode = (mode + (pressed & (B_R|B_Z) ? 1 : MODES-1)) % MODES; is_modern = mode != CLASSIC; draw_menu(focus); }
    if (dx || dy) {
      int fx = button[focus][0] + button[focus][2], fy = button[focus][1] + button[focus][3];
      for (i = 0; i < 21; i++) if (i != focus && i != 2) {          /* 2 is Quit: nothing to quit to */
        int x = button[i][0] + button[i][2] - fx, y = button[i][1] + button[i][3] - fy, along = dx*x + dy*y, off = dx ? y : x;
        if (off < 0) off = -off;
        if (along > 10 && (dy || off < 20) && along + 3*off < score) { score = along + 3*off; best = i; }
      }
      if (best >= 0) { focus = best; draw_menu(focus); }
    }
    if (pressed & (B_A|B_B|B_C)) {
      if (focus < 2) { if (focus == 1 && !last_seed) continue; return focus; }
      if (focus == 3) show_next = 1; else if (focus == 4) show_next = 0;
      else if (focus < 15) start_level = focus - 5; else start_height = heights[focus - 15];
      draw_menu(focus);
    }
    if (pressed & B_START) return 0;
  }
}
/* The original's title film, over its own still sky. Any button skips it. */
static void intro(void) {
  const u32 *s = (const u32 *)ASSET(A_SKY); u32 limit; int x, y, ended = 0;
  stream_start(INTRO);
  if (!stream_stats.playing) return;
  load_palette(0, A_SKYPAL); load_palette(1, A_SKYVPAL);
  for (y = 0; y < SCREEN_H; y++) for (x = 0; x < SCREEN_W; x += 4) *(volatile u32 *)(LAYER0 + y*512 + x) = *s++;
  video_in_front(1); stream_go();
  limit = clock60 + 300;                /* if the disc gives nothing, go on to the menu */
  while (!stream_stats.shown && (int)(clock60 - limit) < 0) wait_60ths(1);
  if (stream_stats.shown) {
    limit = clock60 + 25*60;
    fade(32); poll();
    do {
      wait_60ths(1); poll();
      if (!ended && stream_stats.shown + stream_stats.late >= INTRO_PICTURES) { ended = 1; limit = clock60 + 40; }
    } while ((int)(clock60 - limit) < 0 && !(pressed & (B_START|B_A|B_B|B_C)));
  }
  fade(0); stream_stop(); video_in_front(0);
}
int main(void) {
  int i, j; u8 *p = work;
  hw_init(); scores_load();
  unpack(A_FONT, lettering);
  for (i = 0; i < 8; i++) { unpack(A_TILE0 + i, p); for (j = 0; j < 64; j++) tile[i][j] = p[24 + j]; }
  for (i = 0; i < 10; i++) { unpack(A_DIGIT0 + i, p); for (j = 0; j < 48; j++) digit[i][j] = p[24 + j]; }
  intro();
  for (;;) { 
    int choice = menu(), done;
    fade(0);
    if (choice == SHOW_SCORES) { high_scores(mode, -1, 0); continue; }
    done = play(choice); fade(0); stream_stop();
    if (done) high_scores(mode, is_modern ? modern.score : classic.score, is_modern ? modern.level : classic.level);
  }
}
