/* Multi-tracker hub 2.0: per-profile credentials, offline retry queue, bidirectional SIMKL sync
   & live scrobbling, Trakt ratings & library pull, MDBList user lists & multi-source ratings,
   and AniList GraphQL MediaListCollection + SaveMediaListEntry sync. */
#include "core/tracking.h"
#include "core/scrobble.h"
#include "core/store.h"
#include "core/profiles.h"
#include "core/net.h"
#include "core/json.h"
#include "core/httpd.h"
#include "core/app.h"
#include "cJSON.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

static const TrackerInfo INFO[TRK_COUNT] = {
  { TRK_TRAKT,   "trakt",   "Trakt",        "trakt", NULL,           "https://trakt.tv/activate",               0xFFE11D48u, 0xFF881337u, 0xFFFB7185u },
  { TRK_SIMKL,   "simkl",   "SIMKL",        "S",     "simkl.auth",   "https://simkl.com/settings/developer/",   0xFF1E222Du, 0xFF0E1016u, 0xFF38BDF8u },
  { TRK_MDBLIST, "mdblist", "MDBList",      "M",     "mdblist.auth", "https://mdblist.com/preferences/",        0xFF1D4ED8u, 0xFF102A5Cu, 0xFF60A5FAu },
  { TRK_ANILIST, "anilist", "AniList",      "AL",    "anilist.auth", "https://anilist.co/settings/developer",   0xFF0284C7u, 0xFF0C3558u, 0xFF38BDF8u },
  { TRK_WETRAKR, "wetrakr", "WeTrakr",      "we",    "wetrakr.auth", "https://wetrakr.com",                     0xFF2B240Eu, 0xFF151208u, 0xFFFACC15u },
  { TRK_PMDB,    "pmdb",    "PublicMetaDB", "PM",    "pmdb.auth",    "https://publicmetadb.com",                0xFF222630u, 0xFF12141Bu, 0xFFA1A1AAu }
};

typedef struct {
  char token[512];
  char user[96];
  int connected;
} TrkAcct;

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static TrkAcct accts[TRK_COUNT];
static char authPaths[TRK_COUNT][1400];
static char queuePath[1400], ratingsPath[1400];
static int inited;
static unsigned tgen = 1, dataVer = 1, syncGen = 1;

static void bump_gen(void) { __atomic_add_fetch(&tgen, 1, __ATOMIC_RELEASE); }
static void bump_data(void) { __atomic_add_fetch(&dataVer, 1, __ATOMIC_RELEASE); }

static int write_atomic(const char *path, const char *data, size_t len) {
  if (!path || !*path || !data) return 0;
  char tmp[1460];
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  if (!f) return 0;
  int ok = fwrite(data, 1, len, f) == len && fflush(f) == 0;
  if (ok) (void)fsync(fileno(f));
  fclose(f);
  if (ok) ok = rename(tmp, path) == 0;
  else remove(tmp);
  return ok;
}

static void base_imdb(const char *id, char *out, size_t cap) {
  out[0] = 0;
  if (!id || strncmp(id, "tt", 2)) return;
  size_t n = strcspn(id, ":");
  if (n >= cap) n = cap - 1;
  memcpy(out, id, n);
  out[n] = 0;
}

static void simkl_hdrs(const char *tok, char *out, size_t cap) {
  const char *col = strchr(tok, ':');
  if (col && col > tok && col[1])
    snprintf(out, cap, "simkl-api-key: %.*s\nAuthorization: Bearer %s", (int)(col - tok), tok, col + 1);
  else
    snprintf(out, cap, "Authorization: Bearer %s", tok);
}

static int get_tok(int svc, char *tok, size_t cap, char *usr, size_t ucap) {
  if (tok && cap) tok[0] = 0;
  if (usr && ucap) usr[0] = 0;
  if (svc <= 0 || svc >= TRK_COUNT) return 0;
  pthread_mutex_lock(&mu);
  int on = accts[svc].connected;
  if (on && tok && cap) snprintf(tok, cap, "%s", accts[svc].token);
  if (on && usr && ucap) snprintf(usr, ucap, "%s", accts[svc].user);
  pthread_mutex_unlock(&mu);
  return on && (!tok || tok[0] != 0);
}

/* ---- Local per-profile user ratings cache (1..10) ----------------------------------------- */
#define MAX_RATINGS 256
typedef struct { char id[32]; int score; } UserRating;
static UserRating uRat[MAX_RATINGS];
static int uRatN;

static void ratings_load(void) {
  uRatN = 0;
  if (!ratingsPath[0]) return;
  FILE *f = fopen(ratingsPath, "rb"); if (!f) return;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > 262144) { fclose(f); return; }
  char *buf = malloc((size_t)sz + 1);
  if (!buf) { fclose(f); return; }
  size_t rd = fread(buf, 1, (size_t)sz, f); buf[rd] = 0; fclose(f);
  cJSON *j = cJSON_Parse(buf); free(buf);
  if (!cJSON_IsObject(j)) { cJSON_Delete(j); return; }
  const cJSON *it;
  cJSON_ArrayForEach(it, j) {
    if (uRatN >= MAX_RATINGS || !it->string || !cJSON_IsNumber(it)) continue;
    int sc = (int)it->valuedouble;
    if (sc < 1 || sc > 10) continue;
    snprintf(uRat[uRatN].id, sizeof uRat[uRatN].id, "%s", it->string);
    uRat[uRatN].score = sc;
    uRatN++;
  }
  cJSON_Delete(j);
}

static void ratings_save(void) {
  if (!ratingsPath[0]) return;
  cJSON *j = cJSON_CreateObject();
  for (int i = 0; i < uRatN; i++) cJSON_AddNumberToObject(j, uRat[i].id, uRat[i].score);
  char *s = cJSON_PrintUnformatted(j); cJSON_Delete(j);
  if (s) { write_atomic(ratingsPath, s, strlen(s)); free(s); }
}

static void rating_set_local(const char *id, int score10) {
  if (!id || !*id) return;
  char key[32];
  if (!strncmp(id, "tt", 2)) base_imdb(id, key, sizeof key);
  else snprintf(key, sizeof key, "%s", id);
  if (!key[0]) return;
  for (int i = 0; i < uRatN; i++) {
    if (!strcmp(uRat[i].id, key)) {
      if (score10 < 1 || score10 > 10) {
        memmove(&uRat[i], &uRat[i + 1], sizeof(UserRating) * (size_t)(uRatN - i - 1));
        uRatN--;
      } else uRat[i].score = score10;
      ratings_save(); bump_data(); return;
    }
  }
  if (score10 >= 1 && score10 <= 10) {
    if (uRatN >= MAX_RATINGS) { memmove(&uRat[0], &uRat[1], sizeof(UserRating) * (MAX_RATINGS - 1)); uRatN = MAX_RATINGS - 1; }
    snprintf(uRat[uRatN].id, sizeof uRat[uRatN].id, "%s", key);
    uRat[uRatN].score = score10;
    uRatN++;
    ratings_save(); bump_data();
  }
}

int tracking_user_rating(const char *id) {
  if (!inited) tracking_init();
  if (!id || !*id) return 0;
  char key[32];
  if (!strncmp(id, "tt", 2)) base_imdb(id, key, sizeof key);
  else snprintf(key, sizeof key, "%s", id);
  for (int i = 0; i < uRatN; i++) if (!strcmp(uRat[i].id, key)) return uRat[i].score;
  return 0;
}

/* ---- Disk-persisted Offline Retry Queue --------------------------------------------------- */
#define Q_MAX 64
enum {
  QOP_SIMKL_HIST = 1,
  QOP_SIMKL_UNHIST,
  QOP_SIMKL_RATE,
  QOP_TRAKT_RATE,
  QOP_ANILIST_PROG,
  QOP_ANILIST_RATE
};
typedef struct {
  int op, season, episode, score, tries;
  char type[16], id[64];
  double nextAt;
} QItem;
static QItem qItems[Q_MAX];
static int qCount, qBusy;

static void q_save(void) {
  if (!queuePath[0]) return;
  cJSON *arr = cJSON_CreateArray();
  for (int i = 0; i < qCount; i++) {
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "op", qItems[i].op);
    cJSON_AddStringToObject(o, "type", qItems[i].type);
    cJSON_AddStringToObject(o, "id", qItems[i].id);
    cJSON_AddNumberToObject(o, "s", qItems[i].season);
    cJSON_AddNumberToObject(o, "e", qItems[i].episode);
    cJSON_AddNumberToObject(o, "sc", qItems[i].score);
    cJSON_AddNumberToObject(o, "tr", qItems[i].tries);
    cJSON_AddItemToArray(arr, o);
  }
  char *s = cJSON_PrintUnformatted(arr); cJSON_Delete(arr);
  if (s) { write_atomic(queuePath, s, strlen(s)); free(s); }
}

static void q_load(void) {
  qCount = 0; qBusy = 0;
  if (!queuePath[0]) return;
  FILE *f = fopen(queuePath, "rb"); if (!f) return;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > 131072) { fclose(f); return; }
  char *buf = malloc((size_t)sz + 1);
  if (!buf) { fclose(f); return; }
  size_t rd = fread(buf, 1, (size_t)sz, f); buf[rd] = 0; fclose(f);
  cJSON *arr = cJSON_Parse(buf); free(buf);
  if (!cJSON_IsArray(arr)) { cJSON_Delete(arr); return; }
  const cJSON *o;
  cJSON_ArrayForEach(o, arr) {
    if (qCount >= Q_MAX || !cJSON_IsObject(o)) continue;
    QItem *q = &qItems[qCount++]; memset(q, 0, sizeof *q);
    q->op = (int)js_num(o, "op", 0);
    snprintf(q->type, sizeof q->type, "%s", js_str(o, "type", "movie"));
    snprintf(q->id, sizeof q->id, "%s", js_str(o, "id", ""));
    q->season = (int)js_num(o, "s", -1);
    q->episode = (int)js_num(o, "e", 0);
    q->score = (int)js_num(o, "sc", 0);
    q->tries = (int)js_num(o, "tr", 0);
    q->nextAt = 0;
    if (q->op <= 0 || !q->id[0]) qCount--;
  }
  cJSON_Delete(arr);
}

static void q_drop(int idx) {
  if (idx < 0 || idx >= qCount) return;
  memmove(&qItems[idx], &qItems[idx + 1], sizeof(QItem) * (size_t)(qCount - idx - 1));
  qCount--;
  q_save();
}

static void q_push(int op, const char *type, const char *id, int season, int episode, int score) {
  if (!id || !*id) return;
  /* coalesce duplicate pending operations for the same target */
  for (int i = qBusy ? 1 : 0; i < qCount; i++) {
    if (qItems[i].op == op && !strcmp(qItems[i].id, id) && qItems[i].season == season && qItems[i].episode == episode) {
      qItems[i].score = score; qItems[i].tries = 0; qItems[i].nextAt = 0;
      q_save(); return;
    }
  }
  if (qCount >= Q_MAX) q_drop(qBusy ? 1 : 0);
  if (qCount >= Q_MAX) return;
  QItem *q = &qItems[qCount++]; memset(q, 0, sizeof *q);
  q->op = op;
  snprintf(q->type, sizeof q->type, "%s", (type && *type) ? type : "movie");
  snprintf(q->id, sizeof q->id, "%s", id);
  q->season = season; q->episode = episode; q->score = score;
  q_save();
}

/* ---- SIMKL Bidirectional Cache (watched movies, episodes & library/watchlist) ------------- */
#define SIMKL_MOV_MAX 512
#define SIMKL_EP_MAX  2048
#define TRK_LIB_MAX   512
typedef struct { char id[20]; } SimklMov;
typedef struct { char id[20]; int s, e; } SimklEp;

static SimklMov simklMov[SIMKL_MOV_MAX]; static int simklMovN;
static SimklEp  simklEp[SIMKL_EP_MAX];   static int simklEpN;
static TrkLibEntry simklLib[TRK_LIB_MAX]; static int simklLibN;
static TrkLibEntry traktLib[TRK_LIB_MAX]; static int traktLibN;
static double simklPullAt = -1e9, traktPullAt = -1e9, mdbPullAt = -1e9, aliPullAt = -1e9;
static int simklPulling, traktPulling, mdbPulling, aliPulling;

static void simkl_add_mov(const char *im) {
  if (!im || strncmp(im, "tt", 2) || simklMovN >= SIMKL_MOV_MAX) return;
  for (int i = 0; i < simklMovN; i++) if (!strcmp(simklMov[i].id, im)) return;
  snprintf(simklMov[simklMovN++].id, sizeof simklMov[0].id, "%s", im);
}
static void simkl_rem_mov(const char *im) {
  for (int i = 0; i < simklMovN; i++) if (!strcmp(simklMov[i].id, im)) {
    memmove(&simklMov[i], &simklMov[i + 1], sizeof(SimklMov) * (size_t)(simklMovN - i - 1));
    simklMovN--; return;
  }
}
static void simkl_add_ep(const char *im, int s, int e) {
  if (!im || strncmp(im, "tt", 2) || s < 0 || e <= 0 || simklEpN >= SIMKL_EP_MAX) return;
  for (int i = 0; i < simklEpN; i++) if (simklEp[i].s == s && simklEp[i].e == e && !strcmp(simklEp[i].id, im)) return;
  snprintf(simklEp[simklEpN].id, sizeof simklEp[0].id, "%s", im);
  simklEp[simklEpN].s = s; simklEp[simklEpN].e = e; simklEpN++;
}
static void simkl_rem_ep(const char *im, int s, int e) {
  for (int i = 0; i < simklEpN; i++) if (simklEp[i].s == s && simklEp[i].e == e && !strcmp(simklEp[i].id, im)) {
    memmove(&simklEp[i], &simklEp[i + 1], sizeof(SimklEp) * (size_t)(simklEpN - i - 1));
    simklEpN--; return;
  }
}

int tracking_simkl_movie_watched(const char *imdbId) {
  if (!imdbId || strncmp(imdbId, "tt", 2) || tracking_private() || !tracking_connected(TRK_SIMKL)) return 0;
  for (int i = 0; i < simklMovN; i++) if (!strcmp(simklMov[i].id, imdbId)) return 1;
  return 0;
}
int tracking_simkl_show_known(const char *imdbId) {
  if (!imdbId || strncmp(imdbId, "tt", 2) || tracking_private() || !tracking_connected(TRK_SIMKL)) return 0;
  for (int i = 0; i < simklEpN; i++) if (!strcmp(simklEp[i].id, imdbId)) return 1;
  return 0;
}
int tracking_simkl_ep_watched(const char *imdbId, int season, int episode) {
  if (!imdbId || strncmp(imdbId, "tt", 2) || tracking_private() || !tracking_connected(TRK_SIMKL)) return 0;
  for (int i = 0; i < simklEpN; i++) if (simklEp[i].s == season && simklEp[i].e == episode && !strcmp(simklEp[i].id, imdbId)) return 1;
  return 0;
}

static void add_lib_entry(TrkLibEntry *dst, int *cnt, const char *id, const char *type, const char *name, int year, const char *poster, int watched, double at) {
  if (!id || !*id || !name || !*name || *cnt >= TRK_LIB_MAX) return;
  for (int i = 0; i < *cnt; i++) {
    if (!strcmp(dst[i].id, id)) {
      if (watched) dst[i].watched = 1;
      if (at > dst[i].addedAt) dst[i].addedAt = at;
      return;
    }
  }
  TrkLibEntry *e = &dst[(*cnt)++]; memset(e, 0, sizeof *e);
  snprintf(e->id, sizeof e->id, "%s", id);
  snprintf(e->type, sizeof e->type, "%s", type);
  snprintf(e->name, sizeof e->name, "%s", name);
  e->year = year;
  if (poster && *poster) snprintf(e->poster, sizeof e->poster, "%s", poster);
  else if (!strncmp(id, "tt", 2)) snprintf(e->poster, sizeof e->poster, "https://images.metahub.space/poster/medium/%s/img", id);
  e->watched = watched;
  e->addedAt = at > 0 ? at : (double)time(NULL) * 1000.0;
}

static void on_simkl_all(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; simklPulling = 0;
  if ((unsigned)(uintptr_t)ud != syncGen || st != 200 || !b) return;
  cJSON *j = cJSON_Parse((const char *)b); if (!j) return;
  simklMovN = 0; simklEpN = 0; simklLibN = 0;
  const cJSON *m;
  cJSON_ArrayForEach(m, js_arr(j, "movies")) {
    const cJSON *mv = js_obj(m, "movie"), *ids = js_obj(mv, "ids");
    const char *im = js_str(ids, "imdb", ""), *nm = js_str(mv, "title", ""), *stStr = js_str(m, "status", "");
    int yr = (int)js_num(mv, "year", 0), done = !strcmp(stStr, "completed");
    if (!strncmp(im, "tt", 2)) {
      if (done) simkl_add_mov(im);
      char pbuf[320] = ""; const char *po = js_str(mv, "poster", "");
      if (po && *po) snprintf(pbuf, sizeof pbuf, "https://simkl.in/posters/%s_m.jpg", po);
      add_lib_entry(simklLib, &simklLibN, im, "movie", nm, yr, pbuf, done, 0);
    }
  }
  const cJSON *sh;
  cJSON_ArrayForEach(sh, js_arr(j, "shows")) {
    const cJSON *so = js_obj(sh, "show"), *ids = js_obj(so, "ids");
    const char *im = js_str(ids, "imdb", ""), *nm = js_str(so, "title", ""), *stStr = js_str(sh, "status", "");
    int yr = (int)js_num(so, "year", 0), done = !strcmp(stStr, "completed");
    if (!strncmp(im, "tt", 2)) {
      const cJSON *sea;
      cJSON_ArrayForEach(sea, js_arr(sh, "seasons")) {
        int sn = (int)js_num(sea, "number", 0);
        const cJSON *ep;
        cJSON_ArrayForEach(ep, js_arr(sea, "episodes")) {
          int en = (int)js_num(ep, "number", 0);
          if (en > 0) simkl_add_ep(im, sn, en);
        }
      }
      char pbuf[320] = ""; const char *po = js_str(so, "poster", "");
      if (po && *po) snprintf(pbuf, sizeof pbuf, "https://simkl.in/posters/%s_m.jpg", po);
      add_lib_entry(simklLib, &simklLibN, im, "series", nm, yr, pbuf, done, 0);
    }
  }
  cJSON_Delete(j);
  bump_data();
}

/* ---- Trakt Watchlist/Library pull (for librarySource == "trakt") -------------------------- */
static void on_trakt_lib(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; traktPulling = 0;
  if ((unsigned)(uintptr_t)ud != syncGen || st != 200 || !b) return;
  cJSON *arr = cJSON_Parse((const char *)b);
  if (!cJSON_IsArray(arr)) { cJSON_Delete(arr); return; }
  traktLibN = 0;
  const cJSON *it;
  cJSON_ArrayForEach(it, arr) {
    const char *ty = js_str(it, "type", "");
    const cJSON *obj = !strcmp(ty, "show") ? js_obj(it, "show") : js_obj(it, "movie");
    if (!obj) continue;
    const char *im = js_str(js_obj(obj, "ids"), "imdb", "");
    const char *nm = js_str(obj, "title", "");
    int yr = (int)js_num(obj, "year", 0);
    if (!strncmp(im, "tt", 2))
      add_lib_entry(traktLib, &traktLibN, im, !strcmp(ty, "show") ? "series" : "movie", nm, yr, "", 0, 0);
  }
  cJSON_Delete(arr);
  bump_data();
}

int tracking_library_entries(const char *src, const TrkLibEntry **out) {
  if (out) *out = NULL;
  if (!src) return 0;
  if (!strcmp(src, "simkl") && tracking_connected(TRK_SIMKL)) {
    if (out) *out = simklLib;
    return simklLibN;
  }
  if (!strcmp(src, "trakt") && tracking_connected(TRK_TRAKT)) {
    if (out) *out = traktLib;
    return traktLibN;
  }
  return 0;
}

/* ---- MDBList User Custom Lists & Multi-Source Ratings ------------------------------------- */
#define MDB_LIST_MAX 16
typedef struct { int id; char name[80], mediatype[16]; } MdbList;
static MdbList mdbLists[MDB_LIST_MAX];
static int mdbListN;

static void on_mdb_lists(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; mdbPulling = 0;
  if ((unsigned)(uintptr_t)ud != syncGen || st != 200 || !b) return;
  cJSON *arr = cJSON_Parse((const char *)b);
  if (!cJSON_IsArray(arr)) { cJSON_Delete(arr); return; }
  mdbListN = 0;
  const cJSON *o;
  cJSON_ArrayForEach(o, arr) {
    if (mdbListN >= MDB_LIST_MAX || !cJSON_IsObject(o)) continue;
    int id = (int)js_num(o, "id", 0);
    const char *nm = js_str(o, "name", "");
    if (id <= 0 || !*nm) continue;
    mdbLists[mdbListN].id = id;
    snprintf(mdbLists[mdbListN].name, sizeof mdbLists[0].name, "%s", nm);
    snprintf(mdbLists[mdbListN].mediatype, sizeof mdbLists[0].mediatype, "%s", !strcmp(js_str(o, "mediatype", ""), "show") ? "series" : "movie");
    mdbListN++;
  }
  cJSON_Delete(arr);
  bump_data();
}

int tracking_mdblist_defs(CatalogDef *out, int max) {
  if (!out || max <= 0 || !tracking_connected(TRK_MDBLIST) || mdbListN <= 0) return 0;
  int n = 0;
  for (int i = 0; i < mdbListN && n < max; i++) {
    CatalogDef *d = &out[n++]; memset(d, 0, sizeof *d);
    snprintf(d->title, sizeof d->title, "MDBList · %s", mdbLists[i].name);
    snprintf(d->type, sizeof d->type, "%s", mdbLists[i].mediatype);
    snprintf(d->url, sizeof d->url, "mdblist:%d/%s", mdbLists[i].id, mdbLists[i].mediatype);
    snprintf(d->key, sizeof d->key, "mdbl_%d", mdbLists[i].id);
  }
  return n;
}

int tracking_mdblist_is(const char *url) { return url && !strncmp(url, "mdblist:", 8); }

typedef struct { NetCb cb; void *ud; char type[16]; } MdbFetchCtx;
static void on_mdb_items(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; MdbFetchCtx *ctx = ud; if (!ctx) return;
  NetCb cb = ctx->cb; void *cud = ctx->ud; char ty[16]; snprintf(ty, sizeof ty, "%s", ctx->type);
  free(ctx);
  if (st != 200 || !b) { if (cb) cb(st, NULL, 0, cud); return; }
  cJSON *arr = cJSON_Parse((const char *)b);
  if (!cJSON_IsArray(arr)) { cJSON_Delete(arr); if (cb) cb(0, NULL, 0, cud); return; }
  cJSON *wrap = cJSON_CreateObject(), *metas = cJSON_AddArrayToObject(wrap, "metas");
  const cJSON *o;
  cJSON_ArrayForEach(o, arr) {
    const char *im = js_str(o, "imdb_id", ""), *nm = js_str(o, "title", "");
    const char *mt = js_str(o, "mediatype", "");
    int yr = (int)js_num(o, "release_year", 0);
    if (strncmp(im, "tt", 2) || !*nm) continue;
    cJSON *m = cJSON_CreateObject();
    cJSON_AddStringToObject(m, "id", im);
    cJSON_AddStringToObject(m, "type", !strcmp(mt, "show") ? "series" : (!strcmp(mt, "movie") ? "movie" : ty));
    cJSON_AddStringToObject(m, "name", nm);
    if (yr > 1880) { char yb[16]; snprintf(yb, sizeof yb, "%d", yr); cJSON_AddStringToObject(m, "releaseInfo", yb); }
    char po[128]; snprintf(po, sizeof po, "https://images.metahub.space/poster/medium/%s/img", im);
    cJSON_AddStringToObject(m, "poster", po);
    cJSON_AddItemToArray(metas, m);
  }
  cJSON_Delete(arr);
  char *s = cJSON_PrintUnformatted(wrap); cJSON_Delete(wrap);
  if (cb) cb(200, (const unsigned char *)(s ? s : "{\"metas\":[]}"), s ? strlen(s) : 12, cud);
  free(s);
}

void tracking_mdblist_fetch(const char *url, NetCb cb, void *ud) {
  char tok[512];
  if (!url || strncmp(url, "mdblist:", 8) || !get_tok(TRK_MDBLIST, tok, sizeof tok, NULL, 0)) {
    if (cb) cb(0, NULL, 0, ud); return;
  }
  int lid = atoi(url + 8);
  const char *sl = strchr(url + 8, '/');
  if (lid <= 0) { if (cb) cb(0, NULL, 0, ud); return; }
  MdbFetchCtx *ctx = calloc(1, sizeof *ctx);
  if (!ctx) { if (cb) cb(0, NULL, 0, ud); return; }
  ctx->cb = cb; ctx->ud = ud; snprintf(ctx->type, sizeof ctx->type, "%s", (sl && !strcmp(sl + 1, "series")) ? "series" : "movie");
  char api[700]; snprintf(api, sizeof api, "https://api.mdblist.com/lists/%d/items?apikey=%s&limit=60", lid, tok);
  net_get(api, on_mdb_items, ctx);
}

#define MDB_RAT_CACHE 128
typedef struct { char id[20]; int state; TrkMdbRatings r; } MdbRatEnt;
static MdbRatEnt mdbRat[MDB_RAT_CACHE]; static int mdbRatHead;

typedef struct { char id[20]; unsigned g; } MdbRatCtx;
static void on_mdb_rat(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; MdbRatCtx *c = ud; if (!c) return;
  unsigned g = c->g; char id[20]; snprintf(id, sizeof id, "%s", c->id); free(c);
  if (g != syncGen) return;
  MdbRatEnt *e = NULL;
  for (int i = 0; i < MDB_RAT_CACHE; i++) if (!strcmp(mdbRat[i].id, id)) { e = &mdbRat[i]; break; }
  if (!e) return;
  if (st != 200 || !b) { e->state = 2; return; }
  cJSON *j = cJSON_Parse((const char *)b);
  if (!j) { e->state = 2; return; }
  const cJSON *r;
  cJSON_ArrayForEach(r, js_arr(j, "ratings")) {
    const char *src = js_str(r, "source", "");
    double val = js_num(r, "value", 0);
    if (!strcmp(src, "imdb") && val > 0) e->r.imdb = (float)val;
    else if (!strcmp(src, "tomatoes") && val > 0) e->r.rt = (int)val;
    else if (!strcmp(src, "metacritic") && val > 0) e->r.meta = (int)val;
    else if (!strcmp(src, "trakt") && val > 0) e->r.trakt = (int)val;
    else if (!strcmp(src, "letterboxd") && val > 0) e->r.letterboxd = (float)val;
  }
  cJSON_Delete(j);
  e->r.ready = 1; e->state = 2;
  bump_data();
}

int tracking_mdblist_ratings(const char *imdbId, TrkMdbRatings *out) {
  if (out) memset(out, 0, sizeof *out);
  if (!imdbId || strncmp(imdbId, "tt", 2)) return 0;
  char tok[512]; if (!get_tok(TRK_MDBLIST, tok, sizeof tok, NULL, 0)) return 0;
  char base[20]; base_imdb(imdbId, base, sizeof base);
  for (int i = 0; i < MDB_RAT_CACHE; i++) {
    if (!strcmp(mdbRat[i].id, base)) {
      if (mdbRat[i].state == 2 && mdbRat[i].r.ready) { if (out) *out = mdbRat[i].r; return 1; }
      return 0;
    }
  }
  MdbRatEnt *e = &mdbRat[mdbRatHead++ % MDB_RAT_CACHE];
  memset(e, 0, sizeof *e); snprintf(e->id, sizeof e->id, "%s", base); e->state = 1;
  MdbRatCtx *c = malloc(sizeof *c);
  if (!c) { e->state = 2; return 0; }
  snprintf(c->id, sizeof c->id, "%s", base); c->g = syncGen;
  char url[700]; snprintf(url, sizeof url, "https://api.mdblist.com/imdb/%s?apikey=%s", base, tok);
  net_get(url, on_mdb_rat, c);
  return 0;
}

/* ---- AniList GraphQL Pull & Mutation Helpers ---------------------------------------------- */
#define ALI_MAX 256
typedef struct { int mediaId, malId, progress, score; char title[96]; } AliEntry;
static AliEntry aliList[ALI_MAX];
static int aliN;

static void on_anilist_list(int st, const unsigned char *b, size_t n, void *ud) {
  (void)n; aliPulling = 0;
  if ((unsigned)(uintptr_t)ud != syncGen || st != 200 || !b) return;
  cJSON *j = cJSON_Parse((const char *)b); if (!j) return;
  const cJSON *lists = js_arr(js_obj(js_obj(j, "data"), "MediaListCollection"), "lists");
  aliN = 0;
  const cJSON *l;
  cJSON_ArrayForEach(l, lists) {
    const cJSON *en;
    cJSON_ArrayForEach(en, js_arr(l, "entries")) {
      if (aliN >= ALI_MAX) break;
      const cJSON *m = js_obj(en, "media");
      int mid = (int)js_num(m, "id", 0); if (mid <= 0) continue;
      AliEntry *a = &aliList[aliN++]; memset(a, 0, sizeof *a);
      a->mediaId = mid;
      a->malId = (int)js_num(m, "idMal", 0);
      a->progress = (int)js_num(en, "progress", 0);
      a->score = (int)js_num(en, "score", 0);
      const cJSON *t = js_obj(m, "title");
      snprintf(a->title, sizeof a->title, "%s", js_str(t, "english", js_str(t, "romaji", "")));
    }
  }
  cJSON_Delete(j);
  bump_data();
}

static int anilist_parse_id(const char *id) {
  if (!id) return 0;
  if (!strncmp(id, "anilist:", 8)) return atoi(id + 8);
  if (!strncmp(id, "mal:", 4)) {
    int mal = atoi(id + 4);
    for (int i = 0; i < aliN; i++) if (aliList[i].malId == mal) return aliList[i].mediaId;
  }
  return 0;
}

/* ---- Offline Queue Dispatch --------------------------------------------------------------- */
static void on_q_done(int st, const unsigned char *b, size_t n, void *ud) {
  (void)b; (void)n;
  if ((unsigned)(uintptr_t)ud != syncGen) { qBusy = 0; return; }
  qBusy = 0;
  if (qCount <= 0) return;
  if (st == 200 || st == 201 || st == 204 || st == 409) { q_drop(0); return; }
  if (st == 400 || st == 401 || st == 403 || st == 404 || st == 422) { q_drop(0); return; }
  QItem *q = &qItems[0];
  q->tries++;
  if (q->tries >= 6) { q_drop(0); return; }
  q->nextAt = app_now() + (st == 429 ? 60.0 : 30.0 * q->tries);
  q_save();
}

static void q_dispatch_one(void) {
  if (qBusy || qCount <= 0) return;
  double now = app_now();
  QItem *q = &qItems[0];
  if (now < q->nextAt) return;

  if (q->op == QOP_SIMKL_HIST || q->op == QOP_SIMKL_UNHIST || q->op == QOP_SIMKL_RATE) {
    char tok[512], base[24], hdr[768];
    if (!get_tok(TRK_SIMKL, tok, sizeof tok, NULL, 0)) { q_drop(0); return; }
    base_imdb(q->id, base, sizeof base);
    if (!base[0]) { q_drop(0); return; }
    cJSON *root = cJSON_CreateObject(), *ids = cJSON_CreateObject();
    cJSON_AddStringToObject(ids, "imdb", base);
    if (q->op == QOP_SIMKL_RATE) {
      cJSON *arr = cJSON_AddArrayToObject(root, !strcmp(q->type, "series") ? "shows" : "movies");
      cJSON *it = cJSON_CreateObject();
      if (q->score >= 1 && q->score <= 10) cJSON_AddNumberToObject(it, "rating", q->score);
      cJSON_AddItemToObject(it, "ids", ids);
      cJSON_AddItemToArray(arr, it);
    } else if (!strcmp(q->type, "series") && q->season >= 0 && q->episode > 0) {
      cJSON *arr = cJSON_AddArrayToObject(root, "shows"), *sh = cJSON_CreateObject();
      cJSON_AddItemToObject(sh, "ids", ids);
      cJSON *ss = cJSON_AddArrayToObject(sh, "seasons"), *so = cJSON_CreateObject();
      cJSON_AddNumberToObject(so, "number", q->season);
      cJSON *es = cJSON_AddArrayToObject(so, "episodes"), *eo = cJSON_CreateObject();
      cJSON_AddNumberToObject(eo, "number", q->episode);
      cJSON_AddItemToArray(es, eo); cJSON_AddItemToArray(ss, so); cJSON_AddItemToArray(arr, sh);
    } else {
      cJSON *arr = cJSON_AddArrayToObject(root, !strcmp(q->type, "series") ? "shows" : "movies");
      cJSON *mv = cJSON_CreateObject(); cJSON_AddItemToObject(mv, "ids", ids); cJSON_AddItemToArray(arr, mv);
    }
    char *body = cJSON_PrintUnformatted(root); cJSON_Delete(root);
    if (!body) { q_drop(0); return; }
    simkl_hdrs(tok, hdr, sizeof hdr);
    const char *url = q->op == QOP_SIMKL_RATE ? (q->score > 0 ? "https://api.simkl.com/sync/ratings" : "https://api.simkl.com/sync/ratings/remove")
                    : q->op == QOP_SIMKL_UNHIST ? "https://api.simkl.com/sync/history/remove"
                    : "https://api.simkl.com/sync/history";
    qBusy = 1;
    if (!net_post_hdr_t(url, body, "application/json", hdr, 12000, on_q_done, (void *)(uintptr_t)syncGen)) {
      qBusy = 0; q->nextAt = now + 20.0;
    }
    free(body);
    return;
  }

  if (q->op == QOP_TRAKT_RATE) {
    if (scrobble_state() != TRAKT_LINKED) { q_drop(0); return; }
    char base[24]; base_imdb(q->id, base, sizeof base);
    if (!base[0]) { q_drop(0); return; }
    cJSON *root = cJSON_CreateObject(), *ids = cJSON_CreateObject();
    cJSON_AddStringToObject(ids, "imdb", base);
    cJSON *arr = cJSON_AddArrayToObject(root, !strcmp(q->type, "series") ? "shows" : "movies");
    cJSON *it = cJSON_CreateObject();
    if (q->score >= 1 && q->score <= 10) cJSON_AddNumberToObject(it, "rating", q->score);
    cJSON_AddItemToObject(it, "ids", ids);
    cJSON_AddItemToArray(arr, it);
    qBusy = 1;
    if (!scrobble_post(q->score > 0 ? "/sync/ratings" : "/sync/ratings/remove", root, on_q_done, (void *)(uintptr_t)syncGen)) {
      qBusy = 0; q->nextAt = now + 20.0;
    }
    return;
  }

  if (q->op == QOP_ANILIST_PROG || q->op == QOP_ANILIST_RATE) {
    char tok[512];
    if (!get_tok(TRK_ANILIST, tok, sizeof tok, NULL, 0)) { q_drop(0); return; }
    int mid = anilist_parse_id(q->id);
    if (mid <= 0) { q_drop(0); return; }
    char gql[320];
    if (q->op == QOP_ANILIST_RATE)
      snprintf(gql, sizeof gql, "{\"query\":\"mutation($m:Int,$s:Int){SaveMediaListEntry(mediaId:$m,scoreRaw:$s){id}}\",\"variables\":{\"m\":%d,\"s\":%d}}", mid, q->score * 10);
    else
      snprintf(gql, sizeof gql, "{\"query\":\"mutation($m:Int,$p:Int){SaveMediaListEntry(mediaId:$m,progress:$p){id}}\",\"variables\":{\"m\":%d,\"p\":%d}}", mid, q->episode > 0 ? q->episode : 1);
    char hdr[640]; snprintf(hdr, sizeof hdr, "Authorization: Bearer %s", tok);
    qBusy = 1;
    if (!net_post_hdr_t("https://graphql.anilist.co", gql, "application/json", hdr, 12000, on_q_done, (void *)(uintptr_t)syncGen)) {
      qBusy = 0; q->nextAt = now + 20.0;
    }
    return;
  }

  q_drop(0);
}

/* ---- Live SIMKL Playback Scrobbler -------------------------------------------------------- */
static struct {
  char key[128], type[16], id[24];
  int season, episode, sent;
  double playSince, lastPos, lastDur;
} SS;

static void simkl_scrobble_post(const char *action, double pct) {
  char tok[512], hdr[768];
  if (tracking_private() || !SS.id[0] || !get_tok(TRK_SIMKL, tok, sizeof tok, NULL, 0)) return;
  if (pct < 0) pct = 0; if (pct > 100) pct = 100;
  cJSON *root = cJSON_CreateObject(), *ids = cJSON_CreateObject();
  cJSON_AddStringToObject(ids, "imdb", SS.id);
  if (!strcmp(SS.type, "series") && SS.season >= 0 && SS.episode > 0) {
    cJSON *sh = cJSON_AddObjectToObject(root, "show"); cJSON_AddItemToObject(sh, "ids", ids);
    cJSON *ep = cJSON_AddObjectToObject(root, "episode");
    cJSON_AddNumberToObject(ep, "season", SS.season); cJSON_AddNumberToObject(ep, "number", SS.episode);
  } else {
    cJSON *mv = cJSON_AddObjectToObject(root, "movie"); cJSON_AddItemToObject(mv, "ids", ids);
  }
  cJSON_AddNumberToObject(root, "progress", (double)((int)(pct * 100)) / 100.0);
  char *body = cJSON_PrintUnformatted(root); cJSON_Delete(root);
  if (!body) return;
  simkl_hdrs(tok, hdr, sizeof hdr);
  char url[96]; snprintf(url, sizeof url, "https://api.simkl.com/scrobble/%s", action);
  net_post_hdr_t(url, body, "application/json", hdr, 12000, NULL, NULL);
  free(body);
}

void tracking_player(const char *type, const char *id, int season, int episode, int state, double pos, double dur) {
  if (tracking_private() || !type || !id || strncmp(id, "tt", 2) || !tracking_connected(TRK_SIMKL)) return;
  char base[24], k[128]; base_imdb(id, base, sizeof base);
  if (!base[0]) return;
  snprintf(k, sizeof k, "%s|%s|%d|%d", type, base, season, episode);
  double now = app_now();
  if (strcmp(k, SS.key)) {
    if (SS.sent && SS.lastDur > 0) simkl_scrobble_post("stop", SS.lastPos / SS.lastDur * 100.0);
    memset(&SS, 0, sizeof SS);
    snprintf(SS.key, sizeof SS.key, "%s", k);
    snprintf(SS.type, sizeof SS.type, "%s", type);
    snprintf(SS.id, sizeof SS.id, "%s", base);
    SS.season = season; SS.episode = episode;
  }
  SS.lastPos = pos; if (dur > 0) SS.lastDur = dur;
  if (dur <= 0) return;
  double pct = pos / dur * 100.0;
  if (state == 1) {
    if (!SS.playSince) SS.playSince = now;
    if (SS.sent != 1 && now - SS.playSince >= 10.0) { simkl_scrobble_post("start", pct); SS.sent = 1; }
  } else {
    SS.playSince = 0;
    if (state == 2 && SS.sent == 1) { simkl_scrobble_post("pause", pct); SS.sent = 2; }
  }
}

void tracking_player_end(double pos, double dur, int ended) {
  if (!SS.key[0]) return;
  if (!tracking_private() && tracking_connected(TRK_SIMKL) && (SS.sent || ended)) {
    double pct = ended ? 100.0 : (dur > 0 ? pos / dur * 100.0 : 0.0);
    if (pct >= 1.0) simkl_scrobble_post("stop", pct);
  }
  memset(&SS, 0, sizeof SS);
}

/* ---- Account Auth & Lifecycle ------------------------------------------------------------- */
const TrackerInfo *tracking_info(int svc) { return (svc >= 0 && svc < TRK_COUNT) ? &INFO[svc] : NULL; }

int tracking_by_key(const char *key) {
  if (!key || !*key) return -1;
  for (int i = 0; i < TRK_COUNT; i++) if (!strcasecmp(INFO[i].key, key)) return i;
  return -1;
}

static void refresh_paths_locked(void) {
  const char *dir = store_data_dir();
  char nm[200];
  for (int i = 0; i < TRK_COUNT; i++) {
    authPaths[i][0] = 0;
    if (i <= 0 || !INFO[i].authFile) continue;
    profiles_person_file(INFO[i].authFile, nm, sizeof nm);
    snprintf(authPaths[i], sizeof authPaths[i], "%s/%s", dir, nm);
  }
  profiles_person_file("tracking-queue.json", nm, sizeof nm);
  snprintf(queuePath, sizeof queuePath, "%s/%s", dir, nm);
  profiles_person_file("tracking-ratings.json", nm, sizeof nm);
  snprintf(ratingsPath, sizeof ratingsPath, "%s/%s", dir, nm);
}

static void auth_path(int svc, char *out, size_t cap) {
  out[0] = 0;
  if (svc <= 0 || svc >= TRK_COUNT || !INFO[svc].authFile) return;
  pthread_mutex_lock(&mu);
  snprintf(out, cap, "%s", authPaths[svc]);
  pthread_mutex_unlock(&mu);
}

static void load_one_locked(int svc) {
  const char *p = (svc > 0 && svc < TRK_COUNT) ? authPaths[svc] : "";
  memset(&accts[svc], 0, sizeof accts[svc]);
  if (!p[0]) return;
  FILE *f = fopen(p, "rb"); if (!f) return;
  char buf[2048]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
  cJSON *j = cJSON_Parse(buf); if (!j) return;
  const char *tok = js_str(j, "token", ""), *usr = js_str(j, "user", "");
  if (tok && *tok) {
    snprintf(accts[svc].token, sizeof accts[svc].token, "%s", tok);
    snprintf(accts[svc].user, sizeof accts[svc].user, "%s", usr ? usr : "");
    accts[svc].connected = 1;
  }
  cJSON_Delete(j);
}

static int save_one_file(int svc, const char *tok, const char *usr) {
  char p[1400]; auth_path(svc, p, sizeof p); if (!p[0]) return 0;
  cJSON *j = cJSON_CreateObject();
  cJSON_AddStringToObject(j, "token", tok);
  cJSON_AddStringToObject(j, "user", usr ? usr : "");
  char *s = cJSON_PrintUnformatted(j); cJSON_Delete(j); if (!s) return 0;
  int ok = write_atomic(p, s, strlen(s));
  free(s);
  return ok;
}

static int tracker_from_phone(const char *svcKey, const char *raw) {
  int svc = tracking_by_key(svcKey);
  if (svc <= 0 || svc >= TRK_COUNT) return 0;
  return tracking_save_token(svc, raw);
}

static void on_anilist_viewer(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; (void)ud;
  if (st != 200 || !body) return;
  cJSON *j = cJSON_Parse((const char *)body); if (!j) return;
  const char *nm = js_str(js_obj(js_obj(j, "data"), "Viewer"), "name", "");
  if (nm && *nm) {
    char tok[512] = "";
    pthread_mutex_lock(&mu);
    if (accts[TRK_ANILIST].connected) {
      snprintf(accts[TRK_ANILIST].user, sizeof accts[TRK_ANILIST].user, "%s", nm);
      snprintf(tok, sizeof tok, "%s", accts[TRK_ANILIST].token);
    }
    pthread_mutex_unlock(&mu);
    if (tok[0]) { save_one_file(TRK_ANILIST, tok, nm); aliPullAt = -1e9; bump_gen(); }
  }
  cJSON_Delete(j);
}

static void reset_caches(void) {
  syncGen++;
  simklMovN = 0; simklEpN = 0; simklLibN = 0; traktLibN = 0; mdbListN = 0; aliN = 0;
  memset(mdbRat, 0, sizeof mdbRat); memset(&SS, 0, sizeof SS);
  simklPullAt = traktPullAt = mdbPullAt = aliPullAt = -1e9;
  simklPulling = traktPulling = mdbPulling = aliPulling = 0;
  qBusy = 0;
}

void tracking_init(void) {
  if (inited) return;
  inited = 1;
  pthread_mutex_lock(&mu);
  refresh_paths_locked();
  for (int i = 1; i < TRK_COUNT; i++) load_one_locked(i);
  pthread_mutex_unlock(&mu);
  q_load();
  ratings_load();
  httpd_set_tracker_handler(tracker_from_phone);
}

void tracking_reload(void) {
  if (!inited) { tracking_init(); return; }
  pthread_mutex_lock(&mu);
  refresh_paths_locked();
  for (int i = 1; i < TRK_COUNT; i++) load_one_locked(i);
  pthread_mutex_unlock(&mu);
  reset_caches();
  q_load();
  ratings_load();
  bump_gen();
  bump_data();
}

void tracking_tick(void) {
  if (!inited) return;
  q_dispatch_one();
  double now = app_now();
  if (now < 3.0) return; /* wait until startup finishes */

  /* SIMKL bidirectional pull (every 15 min) */
  if (!simklPulling && now - simklPullAt >= 900.0) {
    char tok[512];
    if (get_tok(TRK_SIMKL, tok, sizeof tok, NULL, 0)) {
      char hdr[768]; simkl_hdrs(tok, hdr, sizeof hdr);
      simklPullAt = now; simklPulling = 1;
      if (!net_get_hdr("https://api.simkl.com/sync/all-items/?extended=full", hdr, on_simkl_all, (void *)(uintptr_t)syncGen))
        simklPulling = 0;
    }
  }
  /* Trakt Watchlist pull when Library Source == "trakt" (every 15 min) */
  if (!traktPulling && now - traktPullAt >= 900.0 && scrobble_state() == TRAKT_LINKED && !strcmp(tracking_library_src(), "trakt")) {
    traktPullAt = now; traktPulling = 1;
    if (!scrobble_get("/sync/watchlist?extended=full", on_trakt_lib, (void *)(uintptr_t)syncGen))
      traktPulling = 0;
  }
  /* MDBList user lists pull (every 30 min) */
  if (!mdbPulling && now - mdbPullAt >= 1800.0) {
    char tok[512];
    if (get_tok(TRK_MDBLIST, tok, sizeof tok, NULL, 0)) {
      char url[700]; snprintf(url, sizeof url, "https://api.mdblist.com/lists/user?apikey=%s", tok);
      mdbPullAt = now; mdbPulling = 1;
      if (!net_get(url, on_mdb_lists, (void *)(uintptr_t)syncGen)) mdbPulling = 0;
    }
  }
  /* AniList MediaListCollection pull (every 20 min once Viewer name is known) */
  if (!aliPulling && now - aliPullAt >= 1200.0) {
    char tok[512], usr[96];
    if (get_tok(TRK_ANILIST, tok, sizeof tok, usr, sizeof usr) && usr[0] && strcmp(usr, "AniList")) {
      cJSON *vars = cJSON_CreateObject(); cJSON_AddStringToObject(vars, "u", usr);
      cJSON *req = cJSON_CreateObject();
      cJSON_AddStringToObject(req, "query", "query($u:String){MediaListCollection(userName:$u,type:ANIME){lists{entries{progress score(format:POINT_10) media{id idMal title{romaji english}}}}}}");
      cJSON_AddItemToObject(req, "variables", vars);
      char *body = cJSON_PrintUnformatted(req); cJSON_Delete(req);
      if (body) {
        char hdr[640]; snprintf(hdr, sizeof hdr, "Authorization: Bearer %s", tok);
        aliPullAt = now; aliPulling = 1;
        if (!net_post_hdr_t("https://graphql.anilist.co", body, "application/json", hdr, 12000, on_anilist_list, (void *)(uintptr_t)syncGen))
          aliPulling = 0;
        free(body);
      }
    }
  }
}

int tracking_connected(int svc) {
  if (!inited) tracking_init();
  if (svc == TRK_TRAKT) return scrobble_state() == TRAKT_LINKED;
  if (svc < 0 || svc >= TRK_COUNT) return 0;
  pthread_mutex_lock(&mu);
  int c = accts[svc].connected;
  pthread_mutex_unlock(&mu);
  return c;
}

const char *tracking_user(int svc) {
  if (!inited) tracking_init();
  if (svc == TRK_TRAKT) return scrobble_user();
  if (svc < 0 || svc >= TRK_COUNT) return "";
  static char ret[TRK_COUNT][96];
  pthread_mutex_lock(&mu);
  snprintf(ret[svc], sizeof ret[svc], "%s", accts[svc].user);
  pthread_mutex_unlock(&mu);
  return ret[svc];
}

void tracking_disconnect(int svc) {
  if (!inited) tracking_init();
  if (svc == TRK_TRAKT) { scrobble_unlink(); traktLibN = 0; bump_gen(); bump_data(); return; }
  if (svc <= 0 || svc >= TRK_COUNT) return;
  char p[1400]; auth_path(svc, p, sizeof p);
  if (p[0]) store_remove_file(p);
  pthread_mutex_lock(&mu);
  memset(&accts[svc], 0, sizeof accts[svc]);
  pthread_mutex_unlock(&mu);
  if (svc == TRK_SIMKL) { simklMovN = 0; simklEpN = 0; simklLibN = 0; }
  else if (svc == TRK_MDBLIST) { mdbListN = 0; memset(mdbRat, 0, sizeof mdbRat); }
  else if (svc == TRK_ANILIST) { aliN = 0; }
  bump_gen(); bump_data();
}

unsigned tracking_gen(void) { return __atomic_load_n(&tgen, __ATOMIC_ACQUIRE); }
unsigned tracking_data_ver(void) { return __atomic_load_n(&dataVer, __ATOMIC_ACQUIRE); }

static void clean_tok(const char *raw, char *out, size_t cap) {
  size_t o = 0;
  if (!raw) { out[0] = 0; return; }
  for (; *raw && o + 1 < cap; raw++) if (!isspace((unsigned char)*raw)) out[o++] = *raw;
  out[o] = 0;
}

int tracking_save_token(int svc, const char *raw) {
  if (svc <= 0 || svc >= TRK_COUNT) return 0;
  char tok[512]; clean_tok(raw, tok, sizeof tok);
  if (strlen(tok) < 8) return 0;
  char user[96] = "";
  if (svc == TRK_MDBLIST) {
    char url[700]; snprintf(url, sizeof url, "https://api.mdblist.com/user?apikey=%s", tok);
    size_t n = 0; int st = 0; unsigned char *b = net_fetch_sync(url, &n, &st, 10000);
    cJSON *j = (st == 200 && b) ? cJSON_Parse((const char *)b) : NULL; free(b);
    if (!j || !js_str(j, "username", "")[0]) { cJSON_Delete(j); return 0; }
    snprintf(user, sizeof user, "%s", js_str(j, "username", ""));
    cJSON_Delete(j);
  } else if (svc == TRK_SIMKL) {
    char hdr[768]; simkl_hdrs(tok, hdr, sizeof hdr);
    size_t n = 0; int st = 0; unsigned char *b = net_fetch_sync_hdr("https://api.simkl.com/users/settings", hdr, &n, &st, 10000);
    cJSON *j = (st == 200 && b) ? cJSON_Parse((const char *)b) : NULL; free(b);
    if (st != 200 || !j) { cJSON_Delete(j); return 0; }
    const char *nm = js_str(js_obj(j, "user"), "name", "");
    snprintf(user, sizeof user, "%s", (nm && *nm) ? nm : "SIMKL");
    cJSON_Delete(j);
  } else if (svc == TRK_ANILIST) {
    if (strlen(tok) < 20) return 0;
    snprintf(user, sizeof user, "AniList");
  } else {
    snprintf(user, sizeof user, "%s", INFO[svc].name);
  }
  if (!save_one_file(svc, tok, user)) return 0;
  pthread_mutex_lock(&mu);
  snprintf(accts[svc].token, sizeof accts[svc].token, "%s", tok);
  snprintf(accts[svc].user, sizeof accts[svc].user, "%s", user);
  accts[svc].connected = 1;
  pthread_mutex_unlock(&mu);
  if (svc == TRK_SIMKL) simklPullAt = -1e9;
  else if (svc == TRK_MDBLIST) mdbPullAt = -1e9;
  else if (svc == TRK_ANILIST) aliPullAt = -1e9;
  bump_gen(); bump_data();
  if (svc == TRK_ANILIST) {
    char hdr[640]; snprintf(hdr, sizeof hdr, "Authorization: Bearer %s", tok);
    net_post_hdr_t("https://graphql.anilist.co", "{\"query\":\"{ Viewer { name } }\"}", "application/json", hdr, 10000, on_anilist_viewer, NULL);
  }
  return 1;
}

int tracking_private(void) { return !strcmp(store_get("privateViewing", "false"), "true"); }
int tracking_in_app_rating(void) { return strcmp(store_get("inAppRating", "true"), "false") != 0; }
const char *tracking_more_like_src(void) { return store_get("moreLikeSource", "auto"); }
const char *tracking_library_src(void) { return store_get("librarySource", "stremio"); }
const char *tracking_progress_src(void) { return store_get("progressSource", "auto"); }
const char *tracking_anime_id_pref(void) { return store_get("animeIdPref", "imdb"); }

void tracking_on_watched(const char *type, const char *id, int season, int episode) {
  if (tracking_private() || !id || !*id) return;
  if (!inited) tracking_init();
  if (!strncmp(id, "tt", 2) && tracking_connected(TRK_SIMKL)) {
    char base[24]; base_imdb(id, base, sizeof base);
    if (!strcmp(type, "series") && season >= 0 && episode > 0) simkl_add_ep(base, season, episode);
    else if (strcmp(type, "series")) simkl_add_mov(base);
    bump_data();
    q_push(QOP_SIMKL_HIST, type, base, season, episode, 0);
  }
  if (tracking_connected(TRK_ANILIST) && anilist_parse_id(id) > 0)
    q_push(QOP_ANILIST_PROG, type, id, season, episode > 0 ? episode : 1, 0);
}

void tracking_on_unwatched(const char *type, const char *id, int season, int episode) {
  if (tracking_private() || !id || !*id) return;
  if (!inited) tracking_init();
  if (!strncmp(id, "tt", 2) && tracking_connected(TRK_SIMKL)) {
    char base[24]; base_imdb(id, base, sizeof base);
    if (!strcmp(type, "series") && season >= 0 && episode > 0) simkl_rem_ep(base, season, episode);
    else if (strcmp(type, "series")) simkl_rem_mov(base);
    bump_data();
    q_push(QOP_SIMKL_UNHIST, type, base, season, episode, 0);
  }
}

void tracking_on_rating(const char *type, const char *id, int score10) {
  if (tracking_private() || !tracking_in_app_rating() || !id || !*id || score10 < 0 || score10 > 10) return;
  if (!inited) tracking_init();
  rating_set_local(id, score10);
  if (!strncmp(id, "tt", 2)) {
    char base[24]; base_imdb(id, base, sizeof base);
    if (tracking_connected(TRK_SIMKL)) q_push(QOP_SIMKL_RATE, type, base, -1, 0, score10);
    if (tracking_connected(TRK_TRAKT)) q_push(QOP_TRAKT_RATE, type, base, -1, 0, score10);
  }
  if (score10 > 0 && tracking_connected(TRK_ANILIST) && anilist_parse_id(id) > 0)
    q_push(QOP_ANILIST_RATE, type, id, -1, 0, score10);
}
