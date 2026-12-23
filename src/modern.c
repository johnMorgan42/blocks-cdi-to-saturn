#include "modern.h"
/* Same piece numbers as the original, so each shape keeps its original colour:
   O I Z S T J L. 16 bits: 4 rows of 4, spawn position first, then turned clockwise. */
static const unsigned short shape[7][4] = {
  {0x6600,0x6600,0x6600,0x6600},
  {0x0F00,0x2222,0x00F0,0x4444},
  {0xC600,0x2640,0x0C60,0x4C80},
  {0x6C00,0x4620,0x06C0,0x8C40},
  {0x4E00,0x4640,0x0E40,0x4C40},
  {0x8E00,0x6440,0x0E20,0x44C0},
  {0x2E00,0x4460,0x0E80,0xC440},
};
/* wall kicks, x right and y up; [from][0 clockwise, 1 anticlockwise] */
static const signed char kick_most[4][2][5][2] = {
  {{{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}, {{0,0},{1,0},{1,1},{0,-2},{1,-2}}},
  {{{0,0},{1,0},{1,-1},{0,2},{1,2}},     {{0,0},{1,0},{1,-1},{0,2},{1,2}}},
  {{{0,0},{1,0},{1,1},{0,-2},{1,-2}},    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}},
  {{{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},  {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}}},
};
static const signed char kick_i[4][2][5][2] = {
  {{{0,0},{-2,0},{1,0},{-2,-1},{1,2}},   {{0,0},{-1,0},{2,0},{-1,2},{2,-1}}},
  {{{0,0},{-1,0},{2,0},{-1,2},{2,-1}},   {{0,0},{2,0},{-1,0},{2,1},{-1,-2}}},
  {{{0,0},{2,0},{-1,0},{2,1},{-1,-2}},   {{0,0},{1,0},{-2,0},{1,-2},{-2,1}}},
  {{{0,0},{1,0},{-2,0},{1,-2},{-2,1}},   {{0,0},{-2,0},{1,0},{-2,-1},{1,2}}},
};
/* ---- balance: change these two rows to tune modern mode ----
   goal: lines to clear on each level before the next (the last level never ends).
   speed: 1/1024 rows per 1/60 second. These are the usual modern speeds for levels
   1,2,4,5,7,8,10,11,12,13, so ten levels cover what other games spread over 13. */
static const unsigned char goal[10] = {20,25,30,35,40,45,50,55,60,0};
static const unsigned short speed[10] = {17,22,36,48,90,127,266,397,606,935};
/* Marathon carries on: a level every 60 lines, at the usual speeds for levels 14 to 19.
   The last is the fastest there is: a piece appears already at the bottom. */
#define MORE 6
#define MORE_LINES 60
static const unsigned short more_speed[MORE] = {1492,2417,4005,6773,11650,20480};
static int fall_speed(const modern_t *g) { int l = g->level; return l < 10 ? speed[l] : more_speed[l - 10 < MORE ? l - 10 : MORE - 1]; }
#define ROW 1024
#define DAS 10
#define ARR 2
#define LOCK 30
#define MAX_RESETS 15

int modern_cell(int t, int r, int row, int col) { return (shape[t][r] >> (15 - row*4 - col)) & 1; }
static unsigned rnd(modern_t *g, unsigned n) {
  g->rng ^= g->rng << 13; g->rng ^= g->rng >> 17; g->rng ^= g->rng << 5;
  return (g->rng >> 8) % n;
}
static int deal(modern_t *g) {
  int i, t;
  if (!g->bag_left) { for (i = 0; i < 7; i++) g->bag[i] = i; g->bag_left = 7; }
  i = rnd(g, g->bag_left); t = g->bag[i]; g->bag[i] = g->bag[--g->bag_left];
  return t;
}
static int hit(const modern_t *g, int x, int y, int rot) {
  int r, c;
  for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) if (modern_cell(g->type, rot, r, c)) {
    int a = x + c, b = y + r;
    if (a < 0 || a > 9 || b < 0 || b >= ROWS || g->board[b][a]) return 1;
  }
  return 0;
}
static void enter(modern_t *g, int type) {
  g->type = type; g->rot = 0; g->x = 3; g->y = HIDDEN - 2;
  g->gravity = 0; g->lock = 0; g->resets = 0; g->spun = 0; g->lowest = g->y;
  if (hit(g, g->x, g->y, 0)) { g->over = 1; return; }
  if (!hit(g, g->x, g->y + 1, 0)) g->lowest = ++g->y;
}
static void next_piece(modern_t *g) {
  int t = g->next[0];
  g->next[0] = g->next[1]; g->next[1] = g->next[2]; g->next[2] = deal(g);
  enter(g, t);
}
void modern_start(modern_t *g, unsigned seed, int level, int height) {
  unsigned char *p = (unsigned char *)g; unsigned i; int r, k, x;
  for (i = 0; i < sizeof *g; i++) p[i] = 0;
  g->rng = seed * 2654435761u | 1; g->level = level; g->to_go = goal[level]; g->hold = -1; g->combo = -1;
  for (r = 0; r < height; r++) for (k = 0; k < 4; k++) {
    do x = rnd(g, 10); while (g->board[ROWS-1-r][x]);
    g->board[ROWS-1-r][x] = rnd(g, 7) + 1;
  }
  for (k = 0; k < 3; k++) g->next[k] = deal(g);
  next_piece(g);
}
int modern_ghost_y(const modern_t *g) { int y = g->y; while (!hit(g, g->x, y + 1, g->rot)) y++; return y; }

/* a successful move or turn restarts the lock delay, up to a limit */
static void moved(modern_t *g) { if (g->lock && g->resets < MAX_RESETS) { g->lock = 0; g->resets++; } }
static int filled(const modern_t *g, int x, int y) { return x < 0 || x > 9 || y >= ROWS || (y >= 0 && g->board[y][x]); }
/* 0 none, 1 mini, 2 full: at least three of the four corners round the T's middle */
static int t_spin(const modern_t *g) {
  static const signed char front[4][4] = {{0,0,2,0},{2,0,2,2},{0,2,2,2},{0,0,0,2}};
  int n, f;
  if (g->type != 4 || !g->spun) return 0;
  n = filled(g, g->x, g->y) + filled(g, g->x+2, g->y) + filled(g, g->x, g->y+2) + filled(g, g->x+2, g->y+2);
  if (n < 3) return 0;
  f = filled(g, g->x + front[g->rot][0], g->y + front[g->rot][1]) + filled(g, g->x + front[g->rot][2], g->y + front[g->rot][3]);
  return f == 2 || g->kick == 4 ? 2 : 1;
}
static void land(modern_t *g) {
  static const short plain[5] = {0,100,300,500,800}, mini[3] = {100,200,400}, full_spin[4] = {400,800,1200,1600};
  int r, c, k, n = 0, seen = 0, spin = t_spin(g), pts, hard; unsigned rows = 0;
  for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) if (modern_cell(g->type, g->rot, r, c)) {
    g->board[g->y+r][g->x+c] = g->type + 1;
    if (g->y + r >= HIDDEN) seen = 1;
  }
  for (r = 0; r < ROWS; r++) {
    for (c = 0; c < 10 && g->board[r][c]; c++) ;
    if (c == 10) { rows |= 1u << r; n++; }
  }
  pts = spin == 2 ? full_spin[n > 3 ? 3 : n] : spin == 1 ? mini[n > 2 ? 2 : n] : plain[n];
  hard = n && (spin || n == 4);
  g->last_lines = n; g->last_spin = spin; g->last_b2b = hard && g->b2b;
  if (g->last_b2b) pts += pts / 2;
  if (n) { g->b2b = hard; g->combo++; pts += 50 * g->combo; } else g->combo = -1;
  g->score += pts * (g->level + 1);
  on_modern_land(g);
  if (n) {
    on_modern_clear(g, rows);
    for (r = 0; r < ROWS; r++) if (rows >> r & 1) {
      for (k = r; k > 0; k--) for (c = 0; c < 10; c++) g->board[k][c] = g->board[k-1][c];
      for (c = 0; c < 10; c++) g->board[0][c] = 0;
    }
    g->lines += n;
    if ((g->endless || g->level < 9) && (g->to_go -= n) <= 0) { g->level++; g->to_go += g->level < 9 ? goal[g->level] : g->endless ? MORE_LINES : 0; on_modern_level(g); }
  }
  g->held = 0;
  if (!seen && !n) { g->over = 1; return; }
  next_piece(g);
}
static void turn(modern_t *g, int anti) {
  int to = (g->rot + (anti ? 3 : 1)) & 3, i;
  const signed char (*k)[2] = g->type == 1 ? kick_i[g->rot][anti] : kick_most[g->rot][anti];
  if (g->type == 0) return;
  for (i = 0; i < 5; i++) if (!hit(g, g->x + k[i][0], g->y - k[i][1], to)) {
    g->x += k[i][0]; g->y -= k[i][1]; g->rot = to; g->spun = 1; g->kick = i; moved(g);
    return;
  }
}
static void shift(modern_t *g, int d) { if (!hit(g, g->x + d, g->y, g->rot)) { g->x += d; g->spun = 0; moved(g); } }

void modern_step(modern_t *g, int left, int right, int down, int cw, int ccw, int hold, int up) {
  int d = right - left, fall;
  if (g->over) return;
  if (hold && !g->held) {
    int h = g->hold; g->hold = g->type;
    if (h < 0) next_piece(g); else enter(g, h);
    g->held = 1;
    if (g->over) return;
  }
  if (cw) turn(g, 0); else if (ccw) turn(g, 1);
  if (d != g->dir) { g->dir = d; g->das = 0; if (d) shift(g, d); }
  else if (d && ++g->das >= DAS) { g->das -= ARR; shift(g, d); }
  if (up) {
    int y = modern_ghost_y(g);
    if (y != g->y) g->spun = 0;
    g->score += 2 * (y - g->y); g->y = y; land(g);
    return;
  }
  fall = fall_speed(g);
  if (down && fall < ROW * 2) { fall *= 20; if (fall > ROW * 2) fall = ROW * 2; }
  g->gravity += fall;
  while (g->gravity >= ROW) {
    g->gravity -= ROW;
    if (hit(g, g->x, g->y + 1, g->rot)) { g->gravity = 0; break; }
    g->y++; g->spun = 0;
    if (down) g->score++;
    if (g->y > g->lowest) { g->lowest = g->y; g->resets = 0; }
    g->lock = 0;
  }
  if (hit(g, g->x, g->y + 1, g->rot)) { if (++g->lock > LOCK) land(g); }
}
