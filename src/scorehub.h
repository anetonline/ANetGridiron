/* ANetGridiron -- score sharing through the A-Net Score Hub
 * (https://scores.a-net.online), the same hub and protocol PUMPKO and
 * ANetRACE use.
 *
 * The door only appends to data/interbbs-outbox.tsv and reads the cached
 * leaderboards; the network work is done by `anetgridiron -hub sync`, which the
 * door starts in the background on launch and on exit (a sysop may also run
 * it from cron or the Task Scheduler).  Hub configuration: hub/sync.json. */
#ifndef ANETGRIDIRON_SCOREHUB_H
#define ANETGRIDIRON_SCOREHUB_H
#include <stddef.h>

#define HUB_GAME     "anetgridiron"
#define HUB_CHALLENGE   "anetgridiron-daily"     /* the Daily Challenge: a board for each UTC day */
#define HUB_HUB      "https://scores.a-net.online"
#define HUB_CONFIG   "hub/sync.json"
#define HUB_OUTBOX   "data/interbbs-outbox.tsv"

/* the hub keeps two boards per game; ANetGridiron uses them for: */
#define HUB_CAREER   "story"     /* a coach's best season (Coach.points): ten games at most, whatever a sysop allows a day */
#define HUB_BESTDAY  "daily"     /* the first game of a UTC day */

#define HUB_TODAY    "challenge" /* that day's Daily Challenge: the "daily" board of HUB_CHALLENGE */

typedef struct { char bbs[33], player[33]; long score; } HubRow;

int  hub_enabled(void);                                    /* hub/sync.json present */
void hub_queue(const char *player, long score, const char *board);
int  hub_board(const char *board, HubRow *rows, int max, long *age_s);   /* cached copy */
void hub_spawn_sync(void);                                 /* background, never blocks */

/* for the lobby (chat.c): the hub's identity, a signed request, and bits of JSON */
typedef struct { char url[256], game[49], bbs[65], secret[160], chat_url[256], match_url[256]; } HubCfg;
int   hub_load_cfg(HubCfg *c);
char *hub_http(const char *url, const char *body, const char *sig, long *status);
int   hub_json_str(const char *s, const char *key, char *out, size_t cap);
int   hub_json_num(const char *s, const char *key, long long *v);
int   hub_json_escape(const char *src, char *dst, size_t cap);

/* `-hub enroll "BBS"`, `-hub sync`, `-hub test`; returns the exit code, or -1 if argv isn't one */
int  hub_cli(int argc, char *argv[]);

#endif
