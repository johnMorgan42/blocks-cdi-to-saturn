#include "rules.h"
/* 4 rows of 4 bits for each rotation; the high bit is the left column */
static const unsigned short shape[7][4] = {
  {0xCC00,0xCC00,0xCC00,0xCC00},   /* O */
  {0x0F00,0x2222,0x0F00,0x2222},   /* I */
  {0x0C60,0x2640,0x0C60,0x2640},   /* Z */
  {0x06C0,0x4620,0x06C0,0x4620},   /* S */
  {0x0E40,0x4640,0x04E0,0x4C40},   /* T */
  {0x0E20,0x6440,0x08E0,0x44C0},   /* three across, end block below right */
  {0x0E80,0x4460,0x02E0,0x6220},   /* three across, end block below left */
};
static const unsigned char fall_ticks[10] = {14,13,11,10,9,7,6,5,4,2};
static const unsigned short level_lines[10] = {11,21,31,41,51,61,75,90,105,999};

int rules_cell(int t, int r, int row, int col) { return (shape[t][r] >> (15 - row*4 - col)) & 1; }

static void seed_rng(rules_t *g, unsigned seed) {
  unsigned x = seed & 0xffff, a = 0xffff, b = 0x8000; int i;
  for (i = 0; i < 250; i++) { x = x * 0x41c64e6du + 0x3039u; g->rnd[i] = (x >> 16) & 0x7fff; }
  for (i = 0; i < 16; i++) { g->rnd[11*i+3] = (g->rnd[11*i+3] & a) | b; a >>= 1; b >>= 1; }
  g->rnd_i = 0;
}
static unsigned below(rules_t *g, unsigned n) {
  unsigned mask = 1, v;
  while (mask < n) mask = mask*2 + 1;
  /* same width of mask as the original: enough bits to hold n itself */
  if (mask == n - 1) mask = mask*2 + 1;
  do {
    int i = g->rnd_i;
    v = g->rnd[i] ^= g->rnd[i >= 147 ? i - 147 : i + 103];
    g->rnd_i = i == 249 ? 0 : i + 1;
    v &= mask;
  } while (v >= n);
  return v;
}
static int pick(rules_t *g) { return below(g, 700) / 100; }
static void spawn(rules_t *g) {
  g->type = g->next; g->next = pick(g);
  g->rot = 0; g->x = 4; g->y = g->type ? -1 : 0; g->fall = 6;
}
static int hit(const rules_t *g) {
  int r, c;
  for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) if (rules_cell(g->type, g->rot, r, c)) {
    int x = g->x + c, y = g->y + r;
    if (x < 0 || x > 9 || y < 0 || y > 19 || g->board[y][x]) return 1;
  }
  return 0;
}
static void award(rules_t *g) {
  int i = g->level*2 + 19 - g->y;
  if (!(shape[g->type][g->rot] & 0xf000)) i--;
  g->score += g->show_next ? 3 + 3*((i + 1)/2)/2 : 5 + i;
}
static void burn(rules_t *g) {
  int r, c;
  for (r = 0; r < 4; r++) for (c = 0; c < 4; c++)
    if (rules_cell(g->type, g->rot, r, c) && g->y + r >= 0) g->board[g->y+r][g->x+c] = g->type + 1;
}
static void land(rules_t *g) {
  unsigned full = 0; int r, c, k, n = 0;
  burn(g);
  for (r = 0; r < 20; r++) {
    for (c = 0; c < 10 && g->board[r][c]; c++) ;
    if (c == 10) { full |= 1u << r; n++; }
  }
  if (n) {
    on_clear(g, full);
    for (r = 0; r < 20; r++) if (full >> r & 1) {
      for (k = r; k > 0; k--) for (c = 0; c < 10; c++) g->board[k][c] = g->board[k-1][c];
      for (c = 0; c < 10; c++) g->board[0][c] = 0;
    }
    g->lines += n;
    if (g->level < 9 && g->lines >= level_lines[g->level]) {        /* the last level goes on for ever */
      g->level++; g->delay = fall_ticks[g->level];
      on_level(g);
    }
  }
  spawn(g);
  if (hit(g)) { g->over = 1; award(g); }
}
void rules_start(rules_t *g, unsigned seed, int level, int height, int show_next) {
  int r, c, k, x;
  seed_rng(g, seed);
  for (r = 0; r < 20; r++) for (c = 0; c < 10; c++) g->board[r][c] = 0;
  g->level = level; g->lines = g->score = g->over = 0; g->show_next = show_next;
  for (r = 0; r < height; r++) for (k = 0; k < 4; k++) {
    do x = below(g, 10); while (g->board[19-r][x]);
    g->board[19-r][x] = below(g, 7) + 1;
  }
  g->delay = fall_ticks[level]; g->next = pick(g); spawn(g);
  g->repeat = g->dir = 0;
}
void rules_step(rules_t *g, int dx, int rotate, int drop) {
  if (--g->fall <= 0) {
    g->y++;
    if (hit(g)) { g->y--; award(g); land(g); }
    g->fall = g->delay;
  }
  if (g->over) { burn(g); return; }
  if (--g->repeat <= 0) {
    if (dx) {
      g->x += dx;
      if (g->dir != dx) g->repeat = 4;
      g->dir = dx;
      if (hit(g)) g->x -= dx;
    } else g->dir = g->repeat = 0;
  }
  if (drop) {
    award(g);
    for (;;) { g->y++; if (hit(g)) break; on_drop_row(g); }
    g->y--; land(g);
    if (g->over) burn(g);
  } else if (rotate) {
    int o = g->rot;
    g->rot = (o + 1) & 3;
    if (hit(g)) g->rot = o;
  }
}
