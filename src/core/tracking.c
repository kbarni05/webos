/* Multi-tracker hub: per-profile credentials for SIMKL, MDBList, AniList, WeTrakr, PublicMetaDB
   (Trakt delegated to core/scrobble.c), plus Privacy/Sources/Rating hooks and live sync posts. */
#include "core/tracking.h"
#include "core/scrobble.h"
#include "core/store.h"
#include "core/profiles.h"
#include "core/net.h"
#include "core/json.h"
#include "core/httpd.h"
#include "cJSON.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
static char authPaths[TRK_COUNT][1400]; /* cached on main thread; safe to read from httpd thread */
static int inited;
static unsigned tgen = 1;

const TrackerInfo *tracking_info(int svc) { return (svc >= 0 && svc < TRK_COUNT) ? &INFO[svc] : NULL; }

int tracking_by_key(const char *key) {
  if (!key || !*key) return -1;
  for (int i = 0; i < TRK_COUNT; i++) if (!strcasecmp(INFO[i].key, key)) return i;
  return -1;
}

/* Main thread only: snapshot per-profile auth file paths under mutex so httpd thread never calls profiles_person_file() */
static void refresh_paths_locked(void) {
  const char *dir = store_data_dir();
  for (int i = 0; i < TRK_COUNT; i++) {
    authPaths[i][0] = 0;
    if (i <= 0 || !INFO[i].authFile) continue;
    char nm[200]; profiles_person_file(INFO[i].authFile, nm, sizeof nm);
    snprintf(authPaths[i], sizeof authPaths[i], "%s/%s", dir, nm);
  }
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
  char p[1400], tmp[1460]; auth_path(svc, p, sizeof p); if (!p[0]) return 0;
  cJSON *j = cJSON_CreateObject();
  cJSON_AddStringToObject(j, "token", tok);
  cJSON_AddStringToObject(j, "user", usr ? usr : "");
  char *s = cJSON_PrintUnformatted(j); cJSON_Delete(j); if (!s) return 0;
  snprintf(tmp, sizeof tmp, "%s.tmp", p);
  FILE *f = fopen(tmp, "wb"); int ok = 0;
  if (f) {
    size_t len = strlen(s);
    ok = fwrite(s, 1, len, f) == len && fflush(f) == 0;
    if (ok) (void)fsync(fileno(f));
    fclose(f);
    if (ok) ok = rename(tmp, p) == 0; else remove(tmp);
  }
  free(s);
  return ok;
}

static int tracker_from_phone(const char *svcKey, const char *raw) {
  int svc = tracking_by_key(svcKey);
  if (svc <= 0 || svc >= TRK_COUNT) return 0;
  return tracking_save_token(svc, raw);
}

static void bump_gen(void) { __atomic_add_fetch(&tgen, 1, __ATOMIC_RELEASE); }

static void simkl_hdrs(const char *tok, char *out, size_t cap) {
  const char *col = strchr(tok, ':');
  if (col && col > tok && col[1]) {
    snprintf(out, cap, "simkl-api-key: %.*s\nAuthorization: Bearer %s", (int)(col - tok), tok, col + 1);
  } else {
    snprintf(out, cap, "Authorization: Bearer %s", tok);
  }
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
    if (tok[0]) { save_one_file(TRK_ANILIST, tok, nm); bump_gen(); }
  }
  cJSON_Delete(j);
}

void tracking_init(void) {
  if (inited) return;
  inited = 1;
  pthread_mutex_lock(&mu);
  refresh_paths_locked();
  for (int i = 1; i < TRK_COUNT; i++) load_one_locked(i);
  pthread_mutex_unlock(&mu);
  httpd_set_tracker_handler(tracker_from_phone);
}

void tracking_reload(void) {
  if (!inited) { tracking_init(); return; }
  pthread_mutex_lock(&mu);
  refresh_paths_locked();
  for (int i = 1; i < TRK_COUNT; i++) load_one_locked(i);
  pthread_mutex_unlock(&mu);
  bump_gen();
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
  if (svc == TRK_TRAKT) { scrobble_unlink(); bump_gen(); return; }
  if (svc <= 0 || svc >= TRK_COUNT) return;
  char p[1400]; auth_path(svc, p, sizeof p);
  if (p[0]) store_remove_file(p);
  pthread_mutex_lock(&mu);
  memset(&accts[svc], 0, sizeof accts[svc]);
  pthread_mutex_unlock(&mu);
  bump_gen();
}

unsigned tracking_gen(void) { return __atomic_load_n(&tgen, __ATOMIC_ACQUIRE); }

static void clean_tok(const char *raw, char *out, size_t cap) {
  size_t o = 0;
  if (!raw) { out[0] = 0; return; }
  for (; *raw && o + 1 < cap; raw++) if (!isspace((unsigned char)*raw)) out[o++] = *raw;
  out[o] = 0;
}

/* Validates token against the service API where available and persists per-profile */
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
    /* AniList personal access token — accept well-formed JWT/token and resolve Viewer username async */
    if (strlen(tok) < 20) return 0;
    snprintf(user, sizeof user, "AniList");
  } else {
    /* WeTrakr / PublicMetaDB API key */
    snprintf(user, sizeof user, "%s", INFO[svc].name);
  }
  if (!save_one_file(svc, tok, user)) return 0;
  pthread_mutex_lock(&mu);
  snprintf(accts[svc].token, sizeof accts[svc].token, "%s", tok);
  snprintf(accts[svc].user, sizeof accts[svc].user, "%s", user);
  accts[svc].connected = 1;
  pthread_mutex_unlock(&mu);
  bump_gen();
  if (svc == TRK_ANILIST) {
    char hdr[640]; snprintf(hdr, sizeof hdr, "Authorization: Bearer %s", tok);
    net_post_hdr_t("https://graphql.anilist.co", "{\"query\":\"{ Viewer { name } }\"}", "application/json", hdr, 10000, on_anilist_viewer, NULL);
  }
  return 1;
}

int tracking_private(void) { return !strcmp(store_get("privateViewing", "false"), "true"); }
int tracking_in_app_rating(void) { return strcmp(store_get("inAppRating", "true"), "false") != 0; }
const char *tracking_more_like_src(void) { return store_get("moreLikeSource", "auto"); }

void tracking_on_watched(const char *type, const char *id, int season, int episode) {
  if (tracking_private() || !id || !*id) return;
  if (!inited) tracking_init();
  /* SIMKL history sync when connected and item has an IMDb ID */
  if (!strncmp(id, "tt", 2)) {
    char tok[512] = "";
    pthread_mutex_lock(&mu);
    if (accts[TRK_SIMKL].connected) snprintf(tok, sizeof tok, "%s", accts[TRK_SIMKL].token);
    pthread_mutex_unlock(&mu);
    if (tok[0]) {
      char baseId[24]; snprintf(baseId, sizeof baseId, "%.*s", (int)strcspn(id, ":"), id);
      cJSON *root = cJSON_CreateObject(), *ids = cJSON_CreateObject();
      cJSON_AddStringToObject(ids, "imdb", baseId);
      if (type && !strcmp(type, "series") && season >= 0 && episode > 0) {
        cJSON *arr = cJSON_AddArrayToObject(root, "shows"), *sh = cJSON_CreateObject();
        cJSON_AddItemToObject(sh, "ids", ids);
        cJSON *ss = cJSON_AddArrayToObject(sh, "seasons"), *so = cJSON_CreateObject();
        cJSON_AddNumberToObject(so, "number", season);
        cJSON *es = cJSON_AddArrayToObject(so, "episodes"), *eo = cJSON_CreateObject();
        cJSON_AddNumberToObject(eo, "number", episode);
        cJSON_AddItemToArray(es, eo); cJSON_AddItemToArray(ss, so); cJSON_AddItemToArray(arr, sh);
      } else {
        cJSON *arr = cJSON_AddArrayToObject(root, "movies"), *mv = cJSON_CreateObject();
        cJSON_AddItemToObject(mv, "ids", ids);
        cJSON_AddItemToArray(arr, mv);
      }
      char *body = cJSON_PrintUnformatted(root); cJSON_Delete(root);
      if (body) {
        char hdr[768]; simkl_hdrs(tok, hdr, sizeof hdr);
        net_post_hdr_t("https://api.simkl.com/sync/history", body, "application/json", hdr, 12000, NULL, NULL);
        free(body);
      }
    }
  }
}

void tracking_on_rating(const char *type, const char *id, int score10) {
  if (tracking_private() || !tracking_in_app_rating() || !id || strncmp(id, "tt", 2) || score10 < 1 || score10 > 10) return;
  if (!inited) tracking_init();
  char tok[512] = "";
  pthread_mutex_lock(&mu);
  if (accts[TRK_SIMKL].connected) snprintf(tok, sizeof tok, "%s", accts[TRK_SIMKL].token);
  pthread_mutex_unlock(&mu);
  if (tok[0]) {
    char baseId[24]; snprintf(baseId, sizeof baseId, "%.*s", (int)strcspn(id, ":"), id);
    cJSON *root = cJSON_CreateObject(), *ids = cJSON_CreateObject();
    cJSON_AddStringToObject(ids, "imdb", baseId);
    cJSON *arr = cJSON_AddArrayToObject(root, (type && !strcmp(type, "series")) ? "shows" : "movies");
    cJSON *it = cJSON_CreateObject(); cJSON_AddNumberToObject(it, "rating", score10); cJSON_AddItemToObject(it, "ids", ids);
    cJSON_AddItemToArray(arr, it);
    char *body = cJSON_PrintUnformatted(root); cJSON_Delete(root);
    if (body) {
      char hdr[768]; simkl_hdrs(tok, hdr, sizeof hdr);
      net_post_hdr_t("https://api.simkl.com/sync/ratings", body, "application/json", hdr, 12000, NULL, NULL);
      free(body);
    }
  }
}
