#ifndef RULES_H
#define RULES_H
/* Philips CD-i Tetris rules. Port of game-rules/rules.py, which was checked
   against the original program. One rules_step() is one tick (1/30 second). */
typedef struct {
  unsigned short rnd[250]; int rnd_i;
  unsigned char board[20][10];      /* 0 empty, else piece type + 1 */
  int level, lines, score, show_next, over;
  int type, rot, x, y, next;
  int fall, delay, repeat, dir;
} rules_t;
void rules_start(rules_t *g, unsigned seed, int level, int height, int show_next);
void rules_step(rules_t *g, int dx, int rotate, int drop);
int rules_cell(int type, int rot, int row, int col);
/* called while a step runs, so the screen can show it */
void on_drop_row(rules_t *g);
void on_clear(rules_t *g, unsigned rows);
void on_level(rules_t *g);
#endif
