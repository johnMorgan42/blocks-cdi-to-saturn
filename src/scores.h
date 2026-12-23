#ifndef SCORES_H
#define SCORES_H
/* Eight best scores for each of the three modes, kept in the console's own save memory. */
#define SCORES 8
#define NAME_LEN 10
typedef struct { unsigned score; unsigned char level; char name[NAME_LEN + 1]; } score_t;
enum { CLASSIC, MODERN, MARATHON, MODES };
extern score_t scores[MODES][SCORES];
void scores_load(void);                 /* once at start-up; empty tables if nothing is saved */
int scores_insert(int table, unsigned score, int level);        /* place taken, or -1 */
const char *scores_save(void);          /* 0 when saved, otherwise why not, ready to show */
#endif
