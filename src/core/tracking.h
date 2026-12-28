/* Multi-tracker hub 2.0 (Trakt, SIMKL, MDBList, AniList, WeTrakr, PublicMetaDB):
   - Per-profile credentials + disk-persisted offline retry queue
   - Bidirectional SIMKL sync (/sync/all-items, live scrobble, history add/remove, ratings)
   - Trakt ratings (/sync/ratings) & Trakt watchlist/library sync
   - MDBList user custom lists as Home/Discover rows + multi-source ratings cache
   - AniList GraphQL MediaListCollection pull + SaveMediaListEntry progress/rating sync
   - Privacy, Sources (librarySource, progressSource, moreLikeSource), In-app rating & Anime ID pref */
#ifndef SB_TRACKING_H
#define SB_TRACKING_H
#include <stdint.h>
#include "core/net.h"
#include "core/stremio.h"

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

typedef struct {
  char id[64], type[16], name[160], poster[320];
  int year, watched;
  double addedAt;
} TrkLibEntry;

typedef struct {
  float imdb, letterboxd;
  int rt, meta, trakt, ready;
} TrkMdbRatings;

void tracking_init(void);
void tracking_reload(void); /* call on profile switch */
void tracking_tick(void);   /* call once per frame on main thread */
const TrackerInfo *tracking_info(int svc);
int  tracking_by_key(const char *key);
int  tracking_connected(int svc);
const char *tracking_user(int svc);   /* "@username" or "" */
void tracking_disconnect(int svc);
int  tracking_save_token(int svc, const char *token); /* called on httpd thread; validates & persists */
unsigned tracking_gen(void);          /* bumps when accounts connect/disconnect */
unsigned tracking_data_ver(void);     /* bumps when synced marks, lists, or ratings update */

/* Privacy, Sources & Tracker preferences */
int tracking_private(void);               /* 1 = Private Viewing active */
int tracking_in_app_rating(void);         /* 1 = Show in-app rating on Detail & Player credits */
const char *tracking_more_like_src(void); /* "auto" | "tmdb" | "trakt" | "addon" */
const char *tracking_library_src(void);   /* "stremio" | "trakt" | "simkl" */
const char *tracking_progress_src(void);  /* "auto" | "stremio" | "trakt" | "simkl" */
const char *tracking_anime_id_pref(void); /* "imdb" | "kitsu" | "mal" | "anilist" */

/* Local + synced 1..10 user ratings */
int  tracking_user_rating(const char *id); /* 0 = unrated, 1..10 = user rating */

/* Sync hooks called on playback completion, manual mark/unmark, or rating */
void tracking_on_watched(const char *type, const char *id, int season, int episode);
void tracking_on_unwatched(const char *type, const char *id, int season, int episode);
void tracking_on_rating(const char *type, const char *id, int score10); /* 0 clears rating */

/* Live playback scrobbling for non-Trakt trackers (SIMKL) */
void tracking_player(const char *type, const char *id, int season, int episode, int state, double pos, double dur);
void tracking_player_end(double pos, double dur, int ended);

/* SIMKL bidirectional watched state (merged into watched badges & CW when connected) */
int  tracking_simkl_movie_watched(const char *imdbId);
int  tracking_simkl_show_known(const char *imdbId);
int  tracking_simkl_ep_watched(const char *imdbId, int season, int episode);

/* External Library source ("trakt" | "simkl") entries for Library screen */
int  tracking_library_entries(const char *src, const TrkLibEntry **out);

/* MDBList user custom lists as Home/Discover rows + multi-source ratings cache */
int  tracking_mdblist_defs(CatalogDef *out, int max);
int  tracking_mdblist_is(const char *url);
void tracking_mdblist_fetch(const char *url, NetCb cb, void *ud);
int  tracking_mdblist_ratings(const char *imdbId, TrkMdbRatings *out);
#endif
