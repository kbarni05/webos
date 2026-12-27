/* Multi-tracker hub (Trakt, SIMKL, MDBList, AniList, WeTrakr, PublicMetaDB) + Privacy,
   Sources, In-app rating, Anime ID preference, and Watched threshold helpers. */
#ifndef SB_TRACKING_H
#define SB_TRACKING_H
#include <stdint.h>

enum {
  TRK_TRAKT = 0,
  TRK_SIMKL,
  TRK_MDBLIST,
  TRK_ANILIST,
  TRK_WETRAKR,
  TRK_PMDB,
  TRK_COUNT
};

typedef struct {
  int id;
  const char *key;       /* "trakt", "simkl", "mdblist", "anilist", "wetrakr", "pmdb" */
  const char *name;      /* Display brand name */
  const char *mono;      /* Short monogram for card watermark/badge */
  const char *authFile;  /* Per-profile auth filename (NULL for Trakt, handled by scrobble.c) */
  const char *helpUrl;   /* Token / API key page shown on companion phone setup */
  uint32_t bgTop, bgBot, accent;
} TrackerInfo;

void tracking_init(void);
void tracking_reload(void); /* call on profile switch */
const TrackerInfo *tracking_info(int svc);
int  tracking_by_key(const char *key);
int  tracking_connected(int svc);
const char *tracking_user(int svc);   /* "@username" or "" */
void tracking_disconnect(int svc);
int  tracking_save_token(int svc, const char *token); /* called on httpd thread; validates & persists */
unsigned tracking_gen(void);

/* Privacy, Sources & Tracker preferences */
int tracking_private(void);          /* 1 = Private Viewing active (no progress, CW, watched, or tracker sync) */
int tracking_in_app_rating(void);    /* 1 = Show in-app rating on Detail & Player credits */
const char *tracking_more_like_src(void); /* "auto" | "tmdb" | "trakt" | "addon" */

/* Sync hooks called on playback completion / manual rating */
void tracking_on_watched(const char *type, const char *id, int season, int episode);
void tracking_on_rating(const char *type, const char *id, int score10);
#endif
