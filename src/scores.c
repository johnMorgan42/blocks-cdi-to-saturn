#include "hw.h"
#include "scores.h"
/* The BIOS supplies the save-memory routines. This never formats the memory and
   never touches a file with another name. */
#define FILE_NAME "CDITETRIS_S"         /* 11 letters, the longest allowed */
score_t scores[MODES][SCORES];
typedef struct { char mark[4]; u32 version, sum; score_t table[MODES][SCORES]; } save_t;
typedef struct { char name[12], comment[11]; u8 language; u32 date, size; u16 blocks; } dir_t;
typedef struct { u32 size, blocks, block_size, free_size, free_blocks, room; } room_t;
typedef struct {
  u32 unused;
  int (*partition)(int, int), (*format)(int), (*status)(int, u32, room_t *), (*write)(int, dir_t *, const void *, int),
      (*read)(int, const char *, void *), (*erase)(int, const char *), (*dir)(int, const char *, int, dir_t *), (*verify)(int, const char *, const void *);
} bup_t;
enum { OK, NONE, UNFORMATTED, PROTECTED, FULL, NOT_FOUND };
static u32 library[4096], workspace[2048];
static save_t file;                     /* version 1 had no Marathon table; it is read and then replaced */
#define OLD_SIZE (sizeof file - sizeof file.table[MARATHON])
static int connected, not_ours;
#ifdef HOST_TEST
#define BUP ((bup_t *)lib_now)
#define BUP_INIT init_at
#else
#define BUP (*(bup_t **)0x06000354)
#define BUP_INIT (*(void (**)(void *, void *, void *))0x06000358)
#endif

static void begin(void) {               /* the reset button must stay off while saves are open */
  static struct { u16 id, partitions; } device[3];
  pad_pause(1); smpc_command(0x19);
  BUP_INIT(library, workspace, device);
  connected = device[0].id != 0;        /* the first is the memory inside the console */
}
static void end(void) { irq_restore(); smpc_command(0x1A); pad_pause(0); }
static u32 checksum(u32 size) {
  const u8 *p = (const u8 *)file.table; u32 i, s = 0x54455452;
  for (i = 0; i < size - (sizeof file - sizeof file.table); i++) s = (s << 5 | s >> 27) ^ p[i];
  return s;
}
static int find(dir_t *d) { return connected ? BUP->dir(0, FILE_NAME, 1, d) : 0; }
void scores_load(void) {
  dir_t d; int t, i, good = 0, tables = MODES;
  begin();
  if (connected && BUP->status(0, sizeof file, &(room_t){0}) == OK && find(&d)) {
    if (d.size == OLD_SIZE) tables = MARATHON;
    if (d.size != sizeof file && d.size != OLD_SIZE) not_ours = 1;    /* from another version: leave it alone */
    else good = BUP->read(0, FILE_NAME, &file) == OK && *(u32 *)file.mark == 0x43444954 && file.sum == checksum(d.size);
    if (good && file.version != (tables == MODES ? 2 : 1)) { good = 0; not_ours = 1; }
  }
  end();
  if (good) for (t = 0; t < tables; t++) for (i = 0; i < SCORES; i++) { scores[t][i] = file.table[t][i]; scores[t][i].name[NAME_LEN] = 0; }
}
int scores_insert(int t, unsigned score, int level) {
  int i, at;
  for (at = 0; at < SCORES && score <= scores[t][at].score; at++) ;
  if (at == SCORES) return -1;
  for (i = SCORES - 1; i > at; i--) scores[t][i] = scores[t][i-1];
  scores[t][at] = (score_t){score, level, ""};
  return at;
}
const char *scores_save(void) {
  dir_t old, d = {FILE_NAME, "HISCORES", 1, 0, sizeof file, 0}; room_t room; int t, i, r;
  if (not_ours) return "NOT SAVED: OTHER VERSION";
  for (t = 0; t < MODES; t++) for (i = 0; i < SCORES; i++) file.table[t][i] = scores[t][i];
  *(u32 *)file.mark = 0x43444954; file.version = 2; file.sum = checksum(sizeof file);
  begin();
  if (!connected) r = NONE;
  else if ((r = BUP->status(0, sizeof file, &room)) == OK) {
    /* replacing a smaller file: be sure the bigger one fits before the old one goes */
    if (find(&old) && old.size < sizeof file && room.free_blocks < 4) r = FULL;
    else r = BUP->write(0, &d, &file, 0);
    if (r == OK) r = BUP->verify(0, FILE_NAME, &file) == OK ? OK : -1;
  }
  end();
  switch (r) {
    case OK: return 0;
    case NONE: return "NOT SAVED: NO MEMORY";
    case UNFORMATTED: return "NOT SAVED: NOT FORMATTED";
    case FULL: return "NOT SAVED: MEMORY FULL";
    default: return "NOT SAVED: MEMORY ERROR";
  }
}
