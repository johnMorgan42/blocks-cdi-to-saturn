#ifndef STREAM_H
#define STREAM_H
/* Plays one scene's moving picture and music from the disc, looping, while the
   game runs. The first SH-2 reads the disc and unpacks the music; the second
   SH-2 unpacks the pictures. File format: tools/stream.c. */
typedef struct { int playing, shown, late, gaps, lowest, refused, rereads, sectors, loops, decode_ms, behind; } stream_stats_t;
extern stream_stats_t stream_stats;
#define SCORE_MUSIC 10                  /* music only, for the high scores */
#define INTRO 11                        /* plays once and stops on its last picture */
#define INTRO_PICTURES 216
void stream_boot(void);                 /* once, before interrupts are on */
void stream_start(int scene);           /* begin reading ahead; nothing shows or sounds yet */
void stream_go(void);                   /* picture and music may start */
void stream_quiet(void);                /* fade the music out over a quarter of a second */
void stream_stop(void);                 /* silence, and layer 1 back to its first bank */
void stream_poll(void);                 /* call often; does a little work each time */
extern volatile int stream_flip;        /* for the V-blank handler: bank to show, or -1 */
#endif
