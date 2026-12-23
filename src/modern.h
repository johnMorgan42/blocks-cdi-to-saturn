#ifndef MODERN_H
#define MODERN_H
/* Modern rules on the original's ten levels and artwork. One modern_step() is 1/60 second. */
#define HIDDEN 4                        /* rows above the visible well */
#define ROWS (20 + HIDDEN)
typedef struct {
  unsigned rng; unsigned char bag[7]; int bag_left;
  unsigned char board[ROWS][10];        /* 0 empty, else piece type + 1 */
  int endless;                          /* Marathon: set after modern_start; levels never stop */
  int level, to_go, lines, score, over;
  int type, rot, x, y, hold, held, next[3];
  int gravity, lock, resets, lowest;
  int dir, das, spun, kick;             /* last move was a spin, and which kick it used */
  int b2b, combo;
  int last_lines, last_spin, last_b2b;  /* what the last landing did, for the on-screen note */
} modern_t;
void modern_start(modern_t *g, unsigned seed, int level, int height);
/* held: left/right/down now; the others are fresh presses */
void modern_step(modern_t *g, int left, int right, int down, int cw, int ccw, int hold, int up);
int modern_cell(int type, int rot, int row, int col);
int modern_ghost_y(const modern_t *g);
void on_modern_clear(modern_t *g, unsigned rows);
void on_modern_level(modern_t *g);
void on_modern_land(modern_t *g);
#endif
