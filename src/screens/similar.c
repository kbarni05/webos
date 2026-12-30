/* Dedicated Entity Hubs 2.0 & More Like This:
   - More Like This (honors moreLikeSource: auto | tmdb | trakt | addon)
   - Person Hub (portrait + bio + All / Cast / Crew filter + filmography)
   - Collection Hub (X / Y watched progress bar + Play Next Unwatched CTA + chronological films)
   - Studio / Network Hub (studio:net:<id> | studio:co:<id> | studio:q:<name> with Popular / Top Rated / Newest) */
#include "screens/similar.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "core/json.h"
#include "ui/gfx.h"
#include "ui/ds.h"
#include "ui/text.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "ui/sound.h"
#include "ui/img.h"
#include "screens/sheet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#include "core/hit.h"
#include "core/net.h"
#include "core/coll.h"
#include "core/taste.h"
#include "core/tmdb.h"
#include "core/trakt.h"
#include "core/store.h"
#include "core/studio_curated.h"

#define COLS 6
#define MAXPT 60
typedef struct { char id[24], type[8], name[128], poster[320]; int isCrew; } PT;
typedef struct { char who[32], bio[420], photo[320]; int n; PT t[MAXPT]; } PersonMem;
static PersonMem pmem[8]; static int pmemN;

static struct {
  DetailParams p; ItemList items; int idx;
  char title[300], sub[220], bio[420], photo[320];
  int loading, empty, person, coll, studio, pendTmdb;
  int hdrZone, hdrIdx; /* 1 = focus on header pills/CTA (Collection Play Next, Person filter, Studio sort) */
  int personFilt;      /* 0 All, 1 Cast, 2 Crew */
  int studioSort;      /* 0 Popular, 1 Top Rated, 2 Newest */
  int studioKind, studioId, studioHub; /* studioKind: 0 company, 1 network; studioHub: index into STUDIO_HUBS or -1 */
  int studioNeedM, studioNeedT, studioGotM, studioGotT;
  ItemList studioM, studioT;
  int collWatched, collTotal, collNextIdx;
  double pendAt; unsigned collVer; char from[16], ckey[24]; double loadT0;
  struct { float x, y; int shown; Timer1 pop; } ring;
  Tween gridY; Timer1 fade; Nudge nudge; unsigned gen;
  PT personAll[MAXPT]; int personAllN;
} G;

static void urlenc_s(const char *s, char *out, size_t cap) {
  size_t o = 0;
  for (; s && *s && o + 4 < cap; s++) {
    unsigned char c = (unsigned char)*s;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') out[o++] = (char)c;
    else o += (size_t)snprintf(out + o, cap - o, "%%%02X", c);
  }
  out[o] = 0;
}

/* ---- Person Hub 2.0 ----------------------------------------------------------------------- */
static void person_apply_filter(void) {
  itemlist_clear(&G.items);
  G.items.items = calloc(MAXPT, sizeof(Item));
  G.items.n = 0;
  for (int i = 0; i < G.personAllN; i++) {
    if (G.personFilt == 1 && G.personAll[i].isCrew) continue;
    if (G.personFilt == 2 && !G.personAll[i].isCrew) continue;
    Item *it = &G.items.items[G.items.n++];
    snprintf(it->id, sizeof it->id, "%s", G.personAll[i].id);
    snprintf(it->type, sizeof it->type, "%s", G.personAll[i].type);
    snprintf(it->name, sizeof it->name, "%s", G.personAll[i].name);
    if (G.personAll[i].poster[0]) snprintf(it->poster, sizeof it->poster, "%s", G.personAll[i].poster);
    else if (!strncmp(G.personAll[i].id, "tt", 2)) snprintf(it->poster, sizeof it->poster, "https://images.metahub.space/poster/small/%s/img", G.personAll[i].id);
  }
  G.loading = 0; G.empty = G.items.n == 0;
  if (G.idx >= G.items.n) G.idx = G.items.n ? G.items.n - 1 : 0;
  G.ring.shown = 0;
}

static void person_show(const PersonMem *m) {
  G.personAllN = m->n < MAXPT ? m->n : MAXPT;
  memcpy(G.personAll, m->t, sizeof(PT) * (size_t)G.personAllN);
  snprintf(G.bio, sizeof G.bio, "%s", m->bio);
  snprintf(G.photo, sizeof G.photo, "%s", m->photo);
  person_apply_filter();
  timer_start(&G.fade, 0.3f); G.idx = 0;
}

static void on_person(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL; const cJSON *b = js_arr(js_obj(j, "results"), "bindings");
  if (!b) { net_json_free(j); G.loading = 0; G.empty = 1; return; }
  PersonMem *m = &pmem[pmemN++ % 8]; memset(m, 0, sizeof *m); snprintf(m->who, sizeof m->who, "%s", G.p.it.id); const cJSON *r;
  cJSON_ArrayForEach(r, b) { if (m->n >= MAXPT) break; const char *tt = js_str(js_obj(r, "imdb"), "value", ""), *nm = js_str(js_obj(r, "lab"), "value", ""); if (!*tt || !*nm) continue;
    PT *t = &m->t[m->n++]; snprintf(t->id, sizeof t->id, "%s", tt); snprintf(t->name, sizeof t->name, "%s", nm); snprintf(t->type, sizeof t->type, "%s", !strcmp(js_str(js_obj(r, "s"), "value", ""), "1") ? "series" : "movie"); }
  net_json_free(j); person_show(m);
}

static void on_tmdb_person_bio(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL; if (!j) return;
  const char *bio = js_str(j, "biography", ""), *pp = js_str(j, "profile_path", ""), *dept = js_str(j, "known_for_department", "");
  if (bio && *bio) snprintf(G.bio, sizeof G.bio, "%s", bio);
  if (pp && *pp) snprintf(G.photo, sizeof G.photo, "https://image.tmdb.org/t/p/w185%s", pp);
  if (dept && *dept && !G.sub[0]) snprintf(G.sub, sizeof G.sub, "%s", T(dept));
  for (int i = 0; i < 8; i++) if (!strcmp(pmem[i].who, G.p.it.id)) {
    snprintf(pmem[i].bio, sizeof pmem[i].bio, "%s", G.bio);
    snprintf(pmem[i].photo, sizeof pmem[i].photo, "%s", G.photo);
    break;
  }
  net_json_free(j);
}

static void on_tmdb_person(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL; if (!j) { G.loading = 0; G.empty = 1; return; }
  PersonMem *m = &pmem[pmemN++ % 8]; memset(m, 0, sizeof *m); snprintf(m->who, sizeof m->who, "%s", G.p.it.id);
  snprintf(m->bio, sizeof m->bio, "%s", G.bio); snprintf(m->photo, sizeof m->photo, "%s", G.photo);
  const cJSON *lists[2] = { js_arr(j, "cast"), js_arr(j, "crew") };
  for (int li = 0; li < 2; li++) { const cJSON *r; cJSON_ArrayForEach(r, lists[li]) {
    if (m->n >= MAXPT) break;
    int tid = (int)js_num(r, "id", 0); const char *mt = js_str(r, "media_type", ""), *nm = js_str(r, "title", js_str(r, "name", ""));
    const char *pp = js_str(r, "poster_path", ""); if (tid <= 0 || !*nm || !*pp) continue;
    char idb[24]; snprintf(idb, sizeof idb, "tmdb:%d", tid);
    int dup = 0; for (int k = 0; k < m->n && !dup; k++) dup = !strcmp(m->t[k].id, idb) && m->t[k].isCrew == li;
    if (dup) continue;
    PT *t = &m->t[m->n++]; memset(t, 0, sizeof *t);
    snprintf(t->id, sizeof t->id, "%s", idb); snprintf(t->type, sizeof t->type, "%s", !strcmp(mt, "tv") ? "series" : "movie");
    snprintf(t->name, sizeof t->name, "%s", nm); snprintf(t->poster, sizeof t->poster, "https://image.tmdb.org/t/p/w342%s", pp);
    t->isCrew = li;
  } }
  net_json_free(j); person_show(m);
}

static void person_load(void) {
  for (int i = 0; i < 8; i++) if (pmem[i].who[0] && !strcmp(pmem[i].who, G.p.it.id)) { person_show(&pmem[i]); return; }
  const char *id = G.p.it.id;
  if (!strncmp(id, "tp:", 3) && atoi(id + 3) > 0) {
    int pid = atoi(id + 3);
    char p1[128], p2[128];
    snprintf(p1, sizeof p1, "/person/%d/combined_credits?language=%s", pid, i18n_lang());
    snprintf(p2, sizeof p2, "/person/%d?language=%s", pid, i18n_lang());
    tmdb_request(p2, on_tmdb_person_bio, (void *)(uintptr_t)G.gen);
    if (tmdb_request(p1, on_tmdb_person, (void *)(uintptr_t)G.gen)) return;
    G.loading = 0; G.empty = 1; return;
  }
  if (strncmp(id, "nm", 2)) { G.loading = 0; G.empty = 1; return; }
  for (const char *q = id + 2; *q; q++) if (*q < '0' || *q > '9') { G.loading = 0; G.empty = 1; return; }
  static const char *FILM = "wd:Q11424 wd:Q24869 wd:Q506240 wd:Q93204 wd:Q202866 wd:Q29168811 wd:Q17123180", *SER = "wd:Q5398426 wd:Q1259759 wd:Q526877 wd:Q581714";
  char q[1600]; snprintf(q, sizeof q, "SELECT ?imdb (SAMPLE(?l) AS ?lab) (MIN(?yy) AS ?yr) (MAX(?ser) AS ?s) (MAX(?sl) AS ?pop) WHERE { ?p wdt:P345 \"%s\" . "
    "{ ?f wdt:P161 ?p } UNION { ?f wdt:P57 ?p } UNION { ?f wdt:P58 ?p } ?f wdt:P345 ?imdb . FILTER(STRSTARTS(?imdb, \"tt\")) "
    "{ ?f wdt:P31 ?t . VALUES ?t { %s } BIND(0 AS ?ser) } UNION { ?f wdt:P31 ?t . VALUES ?t { %s } BIND(1 AS ?ser) } "
    "?f wikibase:sitelinks ?sl . OPTIONAL { ?f wdt:P577 ?d . BIND(YEAR(?d) AS ?yy) } OPTIONAL { ?f rdfs:label ?l . FILTER(LANG(?l) = \"en\") } } GROUP BY ?imdb ORDER BY DESC(?pop) LIMIT 60", id, FILM, SER);
  char u[5200] = "https://query.wikidata.org/sparql?format=json&query="; size_t o = strlen(u);
  for (const char *s = q; *s && o + 4 < sizeof u; s++) { unsigned char c = (unsigned char)*s; if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '!' || c == '~' || c == '*' || c == '\'' || c == '(' || c == ')') u[o++] = (char)c; else o += (size_t)snprintf(u + o, sizeof u - o, "%%%02X", c); }
  u[o] = 0; net_get(u, on_person, (void *)(uintptr_t)G.gen);
}

/* ---- Studio / Network Hub 2.0 (3-Tier: TMDB Hybrid -> Addon Catalog -> Verified Curated Roster) ---- */
static void studio_fetch_discover(void);

static int studio_find_hub(const char *nm, int kind, int tid) {
  if (tid > 0) {
    for (int i = 0; i < STUDIO_HUB_COUNT; i++) {
      if (kind == 1 && STUDIO_HUBS[i].tmdbNetId == tid) return i;
      if (kind == 0 && STUDIO_HUBS[i].tmdbCoId == tid) return i;
    }
  }
  if (!nm || !*nm) return -1;
  for (int i = 0; i < STUDIO_HUB_COUNT; i++) {
    if (!strcasecmp(nm, STUDIO_HUBS[i].name)) return i;
  }
  /* Common aliases & prefix matching (e.g. "Apple TV", "Amazon Prime Video", "HBO Max", "Walt Disney", "A24 Films") */
  static const struct { const char *alias, *canon; } ALIASES[] = {
    { "Apple TV Plus", "Apple TV+" }, { "Apple TV", "Apple TV+" }, { "Apple Original", "Apple TV+" },
    { "HBO Max", "Max" }, { "Amazon Prime", "Prime Video" }, { "Amazon Studios", "Prime Video" },
    { "Amazon MGM", "Prime Video" }, { "Amazon", "Prime Video" },
    { "Disney Plus", "Disney+" }, { "Walt Disney", "Disney+" }, { "Disney", "Disney+" },
    { "Paramount Plus", "Paramount+" }, { "Paramount Pictures", "Paramount+" }, { "Paramount", "Paramount+" },
    { "Ghibli", "Studio Ghibli" }, { "Marvel", "Marvel Studios" },
    { "Warner", "Warner Bros" }, { "Sony", "Sony Pictures" }, { "Columbia Pictures", "Sony Pictures" },
    { "Searchlight", "Searchlight Pictures" }, { "Fox Searchlight", "Searchlight Pictures" },
    { "Criterion Collection", "Criterion" }, { "Blumhouse Productions", "Blumhouse" },
    { "DreamWorks Animation", "DreamWorks" }, { "A24 Films", "A24" },
  };
  for (size_t a = 0; a < sizeof ALIASES / sizeof ALIASES[0]; a++) {
    if (!strncasecmp(nm, ALIASES[a].alias, strlen(ALIASES[a].alias))) {
      for (int i = 0; i < STUDIO_HUB_COUNT; i++) if (!strcasecmp(STUDIO_HUBS[i].name, ALIASES[a].canon)) return i;
    }
  }
  for (int i = 0; i < STUDIO_HUB_COUNT; i++) {
    size_t l = strlen(STUDIO_HUBS[i].name);
    if (l >= 3 && !strncasecmp(nm, STUDIO_HUBS[i].name, l)) return i;
  }
  return -1;
}

static void studio_fill_item_curated(Item *it, const StudioTitle *t) {
  memset(it, 0, sizeof *it);
  snprintf(it->id, sizeof it->id, "%s", t->id);
  snprintf(it->type, sizeof it->type, "%s", t->isTv ? "series" : "movie");
  snprintf(it->name, sizeof it->name, "%s", t->name);
  snprintf(it->poster, sizeof it->poster, "https://images.metahub.space/poster/medium/%s/img", t->id);
  snprintf(it->background, sizeof it->background, "https://images.metahub.space/background/medium/%s/img", t->id);
  if (t->year > 0 && t->rating10 > 0)
    snprintf(it->metaLine, sizeof it->metaLine, "%d  \xc2\xb7  %.1f", (int)t->year, t->rating10 / 10.0f);
  else if (t->year > 0)
    snprintf(it->metaLine, sizeof it->metaLine, "%d", (int)t->year);
}

static int st_cmp_mode;
static const StudioTitle *st_cmp_base;
static int st_idx_cmp(const void *a, const void *b) {
  int ia = *(const int *)a, ib = *(const int *)b;
  const StudioTitle *ta = &st_cmp_base[ia], *tb = &st_cmp_base[ib];
  if (st_cmp_mode == 1) {
    if (tb->rating10 != ta->rating10) return tb->rating10 - ta->rating10;
  } else if (st_cmp_mode == 2) {
    if (tb->year != ta->year) return tb->year - ta->year;
    if (tb->rating10 != ta->rating10) return tb->rating10 - ta->rating10;
  }
  return ia - ib;
}

static void studio_show_curated(int hubIdx) {
  if (hubIdx < 0 || hubIdx >= STUDIO_HUB_COUNT) { G.loading = 0; G.empty = 1; return; }
  const StudioHubDef *h = &STUDIO_HUBS[hubIdx];
  int n = h->ntitles; if (n > 48) n = 48;
  int ord[48];
  for (int i = 0; i < n; i++) ord[i] = i;
  if (G.studioSort != 0 && n > 1) {
    st_cmp_mode = G.studioSort; st_cmp_base = h->titles;
    qsort(ord, (size_t)n, sizeof ord[0], st_idx_cmp);
  }
  itemlist_clear(&G.items);
  G.items.items = calloc((size_t)(n ? n : 1), sizeof(Item));
  G.items.n = 0;
  for (int i = 0; i < n; i++) studio_fill_item_curated(&G.items.items[G.items.n++], &h->titles[ord[i]]);
  G.loading = 0; G.empty = G.items.n == 0;
  timer_start(&G.fade, 0.28f); G.idx = 0; G.ring.shown = 0;
  if (G.items.n && G.items.items[0].background[0]) bg_set(G.items.items[0].background, 0, G.items.items[0].poster);
}

static void on_studio_addon(ItemList *l, int cached, void *ud) {
  (void)cached;
  if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) { if (l) itemlist_free(l); return; }
  if (!l || l->n <= 0) {
    if (l) itemlist_free(l);
    if (G.items.n == 0) {
      if (G.studioHub >= 0) studio_show_curated(G.studioHub);
      else { G.loading = 0; G.empty = 1; }
    }
    return;
  }
  /* Append unique addon catalog items after curated picks (or populate directly for non-curated studios) */
  Item *merged = calloc(48, sizeof(Item));
  int m = 0;
  for (int i = 0; i < G.items.n && m < 48; i++) merged[m++] = G.items.items[i];
  for (int i = 0; i < l->n && m < 48; i++) {
    const Item *it = &l->items[i];
    if (!it->id[0] || !it->name[0]) continue;
    int dup = 0;
    for (int k = 0; k < m && !dup; k++) dup = !strcmp(merged[k].id, it->id);
    if (!dup) merged[m++] = *it;
  }
  itemlist_free(l);
  int had = G.items.n > 0;
  itemlist_clear(&G.items); G.items.items = merged; G.items.n = m;
  G.loading = 0; G.empty = G.items.n == 0;
  if (!had) {
    timer_start(&G.fade, 0.28f); G.idx = 0; G.ring.shown = 0;
    if (G.items.n && G.items.items[0].background[0]) bg_set(G.items.items[0].background, 0, G.items.items[0].poster);
  }
}

static int studio_try_addon_catalog(const char *nm) {
  if (!nm || !*nm) return 0;
  cJSON *ads = sb_addons();
  if (!cJSON_IsArray(ads)) return 0;
  const cJSON *ad;
  cJSON_ArrayForEach(ad, ads) {
    if (!sb_addon_on(ad)) continue;
    const char *tu = js_str(ad, "transportUrl", "");
    const cJSON *man = js_obj(ad, "manifest");
    const cJSON *cats = js_arr(man, "catalogs");
    if (!tu[0] || !cJSON_IsArray(cats)) continue;
    const char *baseEnd = strstr(tu, "/manifest.json");
    if (!baseEnd) continue;
    const cJSON *cat;
    cJSON_ArrayForEach(cat, cats) {
      const char *cid = js_str(cat, "id", ""), *cnm = js_str(cat, "name", ""), *ctype = js_str(cat, "type", "");
      if (!cid[0] || !ctype[0]) continue;
      if (strcmp(ctype, "movie") && strcmp(ctype, "series")) continue;
      /* Skip search-required catalogs */
      int req = 0;
      const cJSON *ex;
      cJSON_ArrayForEach(ex, js_arr(cat, "extra")) {
        if (js_num(ex, "isRequired", 0) != 0) { req = 1; break; }
      }
      if (req) continue;
      int hit = (!strcasecmp(cnm, nm) || !strcasecmp(cid, nm));
      if (!hit && strlen(nm) >= 3) {
        /* Case-insensitive substring match on catalog display name (e.g. "Apple TV+ Top") */
        size_t nl = strlen(nm);
        for (const char *p = cnm; *p && !hit; p++) if (!strncasecmp(p, nm, nl)) hit = 1;
      }
      if (!hit) continue;
      char encId[128], url[640];
      urlenc_s(cid, encId, sizeof encId);
      snprintf(url, sizeof url, "%.*s/catalog/%s/%s.json", (int)(baseEnd - tu), tu, ctype, encId);
      sb_catalog_url(url, ctype, 36, on_studio_addon, (void *)(uintptr_t)G.gen);
      return 1;
    }
  }
  return 0;
}

static void studio_tmdb_parse(ItemList *dst, const cJSON *j, int isTv) {
  itemlist_clear(dst);
  const cJSON *res = js_arr(j, "results");
  if (!cJSON_IsArray(res)) return;
  dst->items = calloc(36, sizeof(Item)); dst->n = 0;
  const cJSON *r;
  cJSON_ArrayForEach(r, res) {
    if (dst->n >= 36) break;
    int tid = (int)js_num(r, "id", 0);
    const char *nm = js_str(r, isTv ? "name" : "title", js_str(r, "title", js_str(r, "name", "")));
    const char *pp = js_str(r, "poster_path", "");
    if (tid <= 0 || !*nm) continue;
    Item *it = &dst->items[dst->n++]; memset(it, 0, sizeof *it);
    snprintf(it->id, sizeof it->id, "tmdb:%d", tid);
    snprintf(it->type, sizeof it->type, "%s", isTv ? "series" : "movie");
    snprintf(it->name, sizeof it->name, "%s", nm);
    if (pp && *pp) snprintf(it->poster, sizeof it->poster, "https://image.tmdb.org/t/p/w342%s", pp);
    const char *bp = js_str(r, "backdrop_path", "");
    if (bp && *bp) snprintf(it->background, sizeof it->background, "https://image.tmdb.org/t/p/w1280%s", bp);
    const char *dt = js_str(r, isTv ? "first_air_date" : "release_date", "");
    double va = js_num(r, "vote_average", 0);
    if (strlen(dt) >= 4 && va >= 1.0) snprintf(it->metaLine, sizeof it->metaLine, "%.4s  \xc2\xb7  %.1f", dt, va);
    else if (strlen(dt) >= 4) snprintf(it->metaLine, sizeof it->metaLine, "%.4s", dt);
  }
}

static void studio_tmdb_finish(void) {
  if ((G.studioNeedM && !G.studioGotM) || (G.studioNeedT && !G.studioGotT)) return;
  Item *out = calloc(48, sizeof(Item));
  int n = 0;
  int maxI = G.studioM.n > G.studioT.n ? G.studioM.n : G.studioT.n;
  for (int i = 0; i < maxI && n < 42; i++) {
    if (G.studioKind == 1) {
      if (i < G.studioT.n && n < 42) out[n++] = G.studioT.items[i];
      if (i < G.studioM.n && n < 42) out[n++] = G.studioM.items[i];
    } else {
      if (i < G.studioM.n && n < 42) out[n++] = G.studioM.items[i];
      if (i < G.studioT.n && n < 42) out[n++] = G.studioT.items[i];
    }
  }
  if (n == 0) {
    free(out);
    if (G.studioHub >= 0) { studio_show_curated(G.studioHub); return; }
    G.loading = 0; G.empty = 1; return;
  }
  itemlist_clear(&G.items); G.items.items = out; G.items.n = n;
  G.loading = 0; G.empty = 0;
  timer_start(&G.fade, 0.3f); G.idx = 0; G.ring.shown = 0;
  if (G.items.n && G.items.items[0].background[0]) bg_set(G.items.items[0].background, 0, G.items.items[0].poster);
}

static void on_studio_movie(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  studio_tmdb_parse(&G.studioM, j, 0);
  net_json_free(j);
  G.studioGotM = 1; studio_tmdb_finish();
}

static void on_studio_tv(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  studio_tmdb_parse(&G.studioT, j, 1);
  net_json_free(j);
  G.studioGotT = 1; studio_tmdb_finish();
}

static void studio_fetch_discover(void) {
  itemlist_clear(&G.studioM); itemlist_clear(&G.studioT);
  G.studioNeedM = G.studioNeedT = G.studioGotM = G.studioGotT = 0;
  if (tmdb_has_key()) {
    static const char *const SORTS[3] = { "popularity.desc", "vote_average.desc&vote_count.gte=150", "primary_release_date.desc" };
    static const char *const SORTS_TV[3] = { "popularity.desc", "vote_average.desc&vote_count.gte=100", "first_air_date.desc" };
    int coId = (G.studioHub >= 0 && STUDIO_HUBS[G.studioHub].tmdbCoId > 0) ? STUDIO_HUBS[G.studioHub].tmdbCoId : (G.studioKind == 0 ? G.studioId : 0);
    int netId = (G.studioHub >= 0 && STUDIO_HUBS[G.studioHub].tmdbNetId > 0) ? STUDIO_HUBS[G.studioHub].tmdbNetId : (G.studioKind == 1 ? G.studioId : 0);
    int provId = (G.studioHub >= 0) ? STUDIO_HUBS[G.studioHub].tmdbProvId : 0;
    char pM[256] = "", pT[256] = "";
    if (coId > 0)
      snprintf(pM, sizeof pM, "/discover/movie?with_companies=%d&sort_by=%s&language=%s&page=1", coId, SORTS[G.studioSort % 3], i18n_lang());
    else if (provId > 0)
      snprintf(pM, sizeof pM, "/discover/movie?with_watch_providers=%d&watch_region=US&sort_by=%s&language=%s&page=1", provId, SORTS[G.studioSort % 3], i18n_lang());
    if (netId > 0)
      snprintf(pT, sizeof pT, "/discover/tv?with_networks=%d&sort_by=%s&language=%s&page=1", netId, SORTS_TV[G.studioSort % 3], i18n_lang());
    if (pM[0] || pT[0]) {
      G.loading = 1; G.empty = 0; G.loadT0 = app_now();
      if (pM[0] && tmdb_request(pM, on_studio_movie, (void *)(uintptr_t)G.gen)) G.studioNeedM = 1;
      if (pT[0] && tmdb_request(pT, on_studio_tv, (void *)(uintptr_t)G.gen)) G.studioNeedT = 1;
      if (G.studioNeedM || G.studioNeedT) return;
    }
  }
  /* Zero-TMDB-key path (or TMDB unavailable): instant verified curated roster + optional addon enrichment */
  if (G.studioHub >= 0) {
    studio_show_curated(G.studioHub);
    if (G.studioSort == 0) studio_try_addon_catalog(STUDIO_HUBS[G.studioHub].name);
    return;
  }
  const char *nm = !strncmp(G.p.it.id, "studio:q:", 9) ? G.p.it.id + 9 : G.p.it.name;
  if (studio_try_addon_catalog(nm)) { G.loading = 1; G.empty = 0; G.loadT0 = app_now(); return; }
  if (nm && *nm) {
    /* Last-resort Cinemeta search so unknown studio chips without TMDB key still surface related titles */
    char enc[160], url[380]; urlenc_s(nm, enc, sizeof enc);
    snprintf(url, sizeof url, CINEMETA "/catalog/movie/top/search=%s.json", enc);
    G.loading = 1; G.empty = 0; G.loadT0 = app_now();
    sb_catalog_url(url, "movie", 24, on_studio_addon, (void *)(uintptr_t)G.gen);
    return;
  }
  G.loading = 0; G.empty = 1;
}

static void on_studio_search(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  const cJSON *r0 = cJSON_GetArrayItem(js_arr(j, "results"), 0);
  int cid = r0 ? (int)js_num(r0, "id", 0) : 0;
  net_json_free(j);
  if (cid <= 0) {
    if (G.studioHub >= 0) { studio_show_curated(G.studioHub); return; }
    studio_fetch_discover();
    return;
  }
  G.studioId = cid; G.studioKind = 0;
  studio_fetch_discover();
}

static void studio_load(void) {
  const char *id = G.p.it.id;
  G.studioId = 0; G.studioKind = 0; G.studioHub = -1;
  if (!strncmp(id, "studio:net:", 11)) {
    G.studioKind = 1; G.studioId = atoi(id + 11);
    G.studioHub = studio_find_hub(G.p.it.name, 1, G.studioId);
    snprintf(G.sub, sizeof G.sub, "%s", T(G.studioHub >= 0 ? STUDIO_HUBS[G.studioHub].tag : "Network"));
    studio_fetch_discover(); return;
  }
  if (!strncmp(id, "studio:co:", 10)) {
    G.studioKind = 0; G.studioId = atoi(id + 10);
    G.studioHub = studio_find_hub(G.p.it.name, 0, G.studioId);
    snprintf(G.sub, sizeof G.sub, "%s", T(G.studioHub >= 0 ? STUDIO_HUBS[G.studioHub].tag : "Studio"));
    studio_fetch_discover(); return;
  }
  const char *nm = !strncmp(id, "studio:q:", 9) ? id + 9 : G.p.it.name;
  G.studioHub = studio_find_hub(nm, -1, 0);
  if (G.studioHub >= 0) {
    const StudioHubDef *h = &STUDIO_HUBS[G.studioHub];
    G.studioKind = (h->tmdbNetId > 0) ? 1 : 0;
    G.studioId = G.studioKind ? h->tmdbNetId : h->tmdbCoId;
    snprintf(G.title, sizeof G.title, "%s", h->name);
    snprintf(G.sub, sizeof G.sub, "%s", T(h->tag));
    studio_fetch_discover(); return;
  }
  snprintf(G.sub, sizeof G.sub, "%s", T("Studio"));
  if (tmdb_has_key() && nm && *nm) {
    char enc[160], path[256]; urlenc_s(nm, enc, sizeof enc);
    snprintf(path, sizeof path, "/search/company?query=%s&page=1", enc);
    if (tmdb_request(path, on_studio_search, (void *)(uintptr_t)G.gen)) return;
  }
  studio_fetch_discover();
}

/* ---- More Like This (honors moreLikeSource: auto | tmdb | trakt | addon) ------------------ */
static ItemList simG, simC; static int simGot, catGot; static double catAt;
static void sim_merge(void) {
  if (!catGot && !simGot) return; int had = G.items.n; char focusId[SB_ID] = ""; if (G.idx < G.items.n) snprintf(focusId, sizeof focusId, "%s", G.items.items[G.idx].id);
  itemlist_clear(&G.items); G.items.items = calloc(40, sizeof(Item)); G.items.n = 0;
  #define ADD(ITM) do { const Item *x_ = (ITM); int dup_ = !strcmp(x_->id, G.p.it.id) || taste_hidden(x_->id); for (int q_ = 0; q_ < G.items.n && !dup_; q_++) dup_ = !strcmp(G.items.items[q_].id, x_->id); if (!dup_ && G.items.n < 40) G.items.items[G.items.n++] = *x_; } while (0)
  { char key[24]; const char *cn = NULL; if (!strcmp(G.p.it.type, "movie") && coll_of(G.p.it.type, G.p.it.id, key, sizeof key, &cn) == 1) { const Coll *c = coll_get(key);
      for (int k = 0; c && k < c->n; k++) { if (!c->part[k].id[0]) continue; Item it; memset(&it, 0, sizeof it); snprintf(it.id, sizeof it.id, "%s", c->part[k].id); snprintf(it.type, sizeof it.type, "%s", c->part[k].type[0] ? c->part[k].type : "movie"); snprintf(it.name, sizeof it.name, "%s", c->part[k].name); snprintf(it.poster, sizeof it.poster, "%s", c->part[k].poster); ADD(&it); } } }
  for (int i = 0; i < simG.n; i++) ADD(&simG.items[i]);
  for (int i = 0; i < simC.n && G.items.n < (simG.n ? 30 : 40); i++) ADD(&simC.items[i]);
  #undef ADD
  G.loading = 0; G.empty = G.items.n == 0; if (!had) { timer_start(&G.fade, 0.3f); G.idx = 0; } else { G.idx = 0; for (int i = 0; i < G.items.n; i++) if (!strcmp(G.items.items[i].id, focusId)) G.idx = i; } G.ring.shown = 0;
}
static void on_sim(ItemList *l, void *ud) { if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) { if (l) itemlist_free(l); return; } itemlist_clear(&simG); if (l) { simG = *l; free(l); } simGot = 1; sim_merge(); }
static void on_tmdb_rec(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  const cJSON *res = js_arr(j, "results");
  if (!res || !cJSON_GetArraySize(res)) { net_json_free(j); simGot = 1; sim_merge(); return; }
  itemlist_clear(&simG); simG.items = calloc(40, sizeof(Item)); simG.n = 0;
  int isSer = !strcmp(G.p.it.type, "series");
  const cJSON *r;
  cJSON_ArrayForEach(r, res) {
    if (simG.n >= 36) break;
    int tid = (int)js_num(r, "id", 0);
    const char *nm = js_str(r, isSer ? "name" : "title", js_str(r, "title", js_str(r, "name", "")));
    const char *pp = js_str(r, "poster_path", "");
    if (tid <= 0 || !*nm) continue;
    Item *it = &simG.items[simG.n++]; memset(it, 0, sizeof *it);
    snprintf(it->id, sizeof it->id, "tmdb:%d", tid);
    snprintf(it->type, sizeof it->type, "%s", isSer ? "series" : "movie");
    snprintf(it->name, sizeof it->name, "%s", nm);
    if (pp && *pp) snprintf(it->poster, sizeof it->poster, "https://image.tmdb.org/t/p/w342%s", pp);
    const char *bp = js_str(r, "backdrop_path", "");
    if (bp && *bp) snprintf(it->background, sizeof it->background, "https://image.tmdb.org/t/p/w1280%s", bp);
  }
  net_json_free(j); simGot = 1; sim_merge();
}
static void on_tmdb_find_rec(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  int isSer = !strcmp(G.p.it.type, "series");
  const cJSON *arr = js_arr(j, isSer ? "tv_results" : "movie_results");
  if (!arr || !cJSON_GetArraySize(arr)) arr = js_arr(j, isSer ? "movie_results" : "tv_results");
  int tid = (arr && cJSON_GetArraySize(arr)) ? (int)js_num(cJSON_GetArrayItem(arr, 0), "id", 0) : 0;
  net_json_free(j);
  if (tid <= 0) { simGot = 1; sim_merge(); return; }
  tmdb_id_put(G.p.it.id, isSer ? "tv" : "movie", tid);
  char path[160]; snprintf(path, sizeof path, "/%s/%d/recommendations?language=%s", isSer ? "tv" : "movie", tid, i18n_lang());
  if (!tmdb_request(path, on_tmdb_rec, ud)) { simGot = 1; sim_merge(); }
}
static void on_trakt_rel(int st, const unsigned char *body, size_t len, void *ud) {
  (void)len; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  cJSON *j = st == 200 ? net_json(body) : NULL;
  if (!cJSON_IsArray(j)) { net_json_free(j); simGot = 1; sim_merge(); return; }
  itemlist_clear(&simG); simG.items = calloc(40, sizeof(Item)); simG.n = 0;
  int isSer = !strcmp(G.p.it.type, "series");
  const cJSON *r;
  cJSON_ArrayForEach(r, j) {
    if (simG.n >= 36) break;
    const char *im = js_str(js_obj(r, "ids"), "imdb", ""), *nm = js_str(r, "title", "");
    if (strncmp(im, "tt", 2) || !*nm) continue;
    Item *it = &simG.items[simG.n++]; memset(it, 0, sizeof *it);
    snprintf(it->id, sizeof it->id, "%s", im);
    snprintf(it->type, sizeof it->type, "%s", isSer ? "series" : "movie");
    snprintf(it->name, sizeof it->name, "%s", nm);
    snprintf(it->poster, sizeof it->poster, "https://images.metahub.space/poster/medium/%s/img", im);
  }
  net_json_free(j); simGot = 1; sim_merge();
}
static void on_cat(ItemList *l, int cached, void *ud) {
  (void)cached; if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) { itemlist_free(l); return; }
  itemlist_clear(&simC); simC = *l; free(l); taste_hide_list(&simC); catGot = 1;
  if (simGot || !SB_TASTE_MORE || !sb_is_imdb(G.p.it.id)) { sim_merge(); return; }
  catAt = app_now();
}
static void sim_set_title(const char *fallback) {
  const char *nm = fallback ? fallback : G.p.it.name;
  if (tmdb_wanted(G.p.it.id)) {
    const TmdbLoc *L = tmdb_loc(G.p.it.type, G.p.it.id, 1);
    if (L && L->name && L->name[0]) nm = L->name;
  }
  if (nm && *nm) snprintf(G.title, sizeof G.title, "%s", T1(SB_TASTE_MORE ? "More like {name}" : "Similar to {name}", "name", nm));
}
static void on_meta(cJSON *m, void *ud) {
  if ((unsigned)(uintptr_t)ud != G.gen || SCR != SCR_SIM) return;
  const char *nm = js_str(m, "locName", NULL);
  if (!nm || !*nm) nm = js_str(m, "name", G.p.it.name);
  sim_set_title(nm);
  const cJSON *gs = js_arr(m, "_genresEn"); if (!gs || !cJSON_GetArraySize(gs)) gs = js_arr(m, "genres");
  const char *g = gs && cJSON_GetArraySize(gs) && cJSON_IsString(cJSON_GetArrayItem(gs, 0)) ? cJSON_GetArrayItem(gs, 0)->valuestring : "";
  for (const char *q = g; *q; q++) if ((unsigned char)*q >= 0x80) { g = ""; break; }
  char u[512], ge[128] = ""; if (*g) { const char *s = g; char *d = ge; while (*s && d < ge + 120) { if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '-') *d++ = *s; else { snprintf(d, 4, "%%%02X", (unsigned char)*s); d += 3; } s++; } *d = 0; }
  if (ge[0]) snprintf(u, sizeof u, CINEMETA "/catalog/%s/top/genre=%s.json", G.p.it.type, ge); else snprintf(u, sizeof u, CINEMETA "/catalog/%s/top.json", G.p.it.type);
  sb_catalog_url(u, G.p.it.type, 31, on_cat, (void *)(uintptr_t)G.gen);
}
static void sim_start(void) {
  itemlist_clear(&simG); itemlist_clear(&simC); simGot = catGot = 0;
  const char *src = store_get("moreLikeSource", "auto");
  if (!strcmp(src, "addon")) { simGot = 1; return; }
  if (!strcmp(G.p.it.type, "movie") && sb_is_imdb(G.p.it.id)) { char key[24]; const char *cn; coll_of(G.p.it.type, G.p.it.id, key, sizeof key, &cn); }
  if (!strcmp(src, "tmdb") && tmdb_has_key()) {
    int isSer = !strcmp(G.p.it.type, "series");
    int tid = !strncmp(G.p.it.id, "tmdb:", 5) ? atoi(G.p.it.id + 5) : tmdb_id_get(G.p.it.id, G.p.it.type, NULL, 0);
    if (tid > 0) {
      char path[160]; snprintf(path, sizeof path, "/%s/%d/recommendations?language=%s", isSer ? "tv" : "movie", tid, i18n_lang());
      if (tmdb_request(path, on_tmdb_rec, (void *)(uintptr_t)G.gen)) return;
    } else if (sb_is_imdb(G.p.it.id)) {
      char path[160]; snprintf(path, sizeof path, "/find/%s?external_source=imdb_id", G.p.it.id);
      if (tmdb_request(path, on_tmdb_find_rec, (void *)(uintptr_t)G.gen)) return;
    }
  }
  if (!strcmp(src, "trakt") && trakt_has_key() && sb_is_imdb(G.p.it.id)) {
    char path[128]; snprintf(path, sizeof path, "/%s/%s/related?limit=32", !strcmp(G.p.it.type, "series") ? "shows" : "movies", G.p.it.id);
    if (trakt_request(path, on_trakt_rel, (void *)(uintptr_t)G.gen)) return;
  }
  if (SB_TASTE_MORE && sb_is_imdb(G.p.it.id)) {
    taste_similar(G.p.it.type, G.p.it.id, on_sim, (void *)(uintptr_t)G.gen);
  } else if (tmdb_has_key()) {
    int isSer = !strcmp(G.p.it.type, "series");
    int tid = !strncmp(G.p.it.id, "tmdb:", 5) ? atoi(G.p.it.id + 5) : tmdb_id_get(G.p.it.id, G.p.it.type, NULL, 0);
    if (tid > 0) {
      char path[160]; snprintf(path, sizeof path, "/%s/%d/recommendations?language=%s", isSer ? "tv" : "movie", tid, i18n_lang());
      if (tmdb_request(path, on_tmdb_rec, (void *)(uintptr_t)G.gen)) return;
    }
    simGot = 1;
  }
}

/* ---- Collection Hub 2.0 ------------------------------------------------------------------- */
static void coll_show(void) {
  if (!G.coll || G.collVer == coll_version()) return; G.collVer = coll_version(); int was = !G.loading;
  const Coll *c = coll_get(G.ckey); if (!c) { if (app_now() - G.loadT0 > 30) { G.loading = 0; G.empty = 1; } return; }
  itemlist_clear(&G.items); G.items.items = calloc((size_t)(c->n ? c->n : 1), sizeof(Item)); G.items.n = 0;
  int first = -1, wcnt = 0;
  for (int i = 0; i < c->n; i++) {
    Item *it = &G.items.items[G.items.n++];
    if (c->part[i].id[0]) snprintf(it->id, sizeof it->id, "%s", c->part[i].id); else snprintf(it->id, sizeof it->id, "tmdb:%d", c->part[i].tmdb);
    snprintf(it->type, sizeof it->type, "%s", c->part[i].type[0] ? c->part[i].type : "movie");
    snprintf(it->name, sizeof it->name, "%s", c->part[i].name);
    snprintf(it->poster, sizeof it->poster, "%s", c->part[i].poster);
    if (c->part[i].year) snprintf(it->metaLine, sizeof it->metaLine, "%d", c->part[i].year);
    int w = lib_item_watched(it);
    if (w) wcnt++; else if (first < 0) first = i;
  }
  G.collWatched = wcnt; G.collTotal = c->n; G.collNextIdx = first;
  if (c->name[0]) snprintf(G.title, sizeof G.title, "%s", c->name);
  { char n[16]; snprintf(n, sizeof n, "%d", c->n); int y0 = c->n ? c->part[0].year : 0, y1 = c->n ? c->part[c->n - 1].year : 0; char yr[24] = ""; if (y0 && y1 && y1 != y0) snprintf(yr, sizeof yr, "  \xc2\xb7  %d\xe2\x80\x93%d", y0, y1); else if (y0) snprintf(yr, sizeof yr, "  \xc2\xb7  %d", y0);
    int nf = 0; for (int i = 0; i < c->n; i++) if (strcmp(c->part[i].type, "series")) nf++;
    snprintf(G.sub, sizeof G.sub, "%s%s", nf == c->n ? T1("{n} films", "n", n) : T1("{n} titles", "n", n), yr); }
  if (was) { if (G.idx >= G.items.n) G.idx = G.items.n ? G.items.n - 1 : 0; return; }
  G.loading = 0; G.empty = G.items.n == 0; timer_start(&G.fade, 0.3f); G.idx = first >= 0 ? first : 0; G.ring.shown = 0;
  if (c->backdrop[0]) bg_set(c->backdrop, 0, c->poster);
}

static int hdr_count(void) {
  if (G.coll && G.collNextIdx >= 0 && G.collNextIdx < G.items.n) return 1;
  if (G.person && G.personAllN > 0) return 3; /* All / Cast / Crew */
  if (G.studio && (G.studioId > 0 || G.studioHub >= 0)) return 3;   /* Popular / Top Rated / Newest */
  return 0;
}

static void enter(const void *pp) {
  if (pp) G.p = *(const DetailParams *)pp;
  G.gen++; itemlist_clear(&G.items); itemlist_clear(&G.studioM); itemlist_clear(&G.studioT);
  G.idx = 0; G.loading = 1; G.loadT0 = app_now(); G.empty = 0; G.ring.shown = 0; tween_set(&G.gridY, 0);
  G.person = !strcmp(G.p.it.type, "person");
  G.coll = !strcmp(G.p.it.type, "collection");
  G.studio = !strcmp(G.p.it.type, "studio");
  G.sub[0] = 0; G.bio[0] = 0; G.photo[0] = 0; G.hdrZone = 0; G.hdrIdx = 0; G.personFilt = 0; G.studioSort = 0; G.personAllN = 0;
  G.studioHub = -1; G.studioNeedM = G.studioNeedT = G.studioGotM = G.studioGotT = 0;
  G.collWatched = 0; G.collTotal = 0; G.collNextIdx = -1;
  if (G.coll) { snprintf(G.ckey, sizeof G.ckey, "%s", !strncmp(G.p.it.id, "coll:", 5) ? G.p.it.id + 5 : G.p.it.id); G.loadT0 = app_now(); G.collVer = 0; snprintf(G.from, sizeof G.from, "%s", G.p.it.videoId); snprintf(G.title, sizeof G.title, "%s", G.p.it.name[0] ? G.p.it.name : T("Collection")); coll_show(); return; }
  if (G.person) { snprintf(G.title, sizeof G.title, "%s", G.p.it.name); person_load(); return; }
  if (G.studio) { snprintf(G.title, sizeof G.title, "%s", G.p.it.name[0] ? G.p.it.name : T("Studio")); studio_load(); return; }
  snprintf(G.title, sizeof G.title, "%s", T(SB_TASTE_MORE ? "More like this" : "Similar"));
  sim_start(); sb_meta(G.p.it.type, G.p.it.id, on_meta, (void *)(uintptr_t)G.gen);
}

static const Item *focused(void) { return (!G.hdrZone && G.idx < G.items.n) ? &G.items.items[G.idx] : NULL; }
static void open_it(const Item *it) {
  if (G.coll && !strncmp(it->id, "tmdb:", 5)) { G.pendTmdb = atoi(it->id + 5); G.pendAt = app_now(); return; }
  DetailParams p; memset(&p, 0, sizeof p); p.it = *it; app_go(SCR_DETAIL, &p, 0);
}

static void hdr_activate(int idx) {
  if (G.coll && G.collNextIdx >= 0 && G.collNextIdx < G.items.n) {
    sound_play(SND_PLAY); open_it(&G.items.items[G.collNextIdx]);
  } else if (G.person && idx >= 0 && idx < 3) {
    if (G.personFilt != idx) { G.personFilt = idx; sound_play(SND_FILTER); person_apply_filter(); }
  } else if (G.studio && idx >= 0 && idx < 3) {
    if (G.studioSort != idx) { G.studioSort = idx; sound_play(SND_FILTER); studio_fetch_discover(); }
  }
}

static int key(int k) {
  int nh = hdr_count();
  if (G.hdrZone && nh > 0) {
    if (k == K_LEFT) { if (G.hdrIdx > 0) { G.hdrIdx--; sound_focus(); } else nudge_start(&G.nudge, k); return 1; }
    if (k == K_RIGHT) { if (G.hdrIdx + 1 < nh) { G.hdrIdx++; sound_focus(); } else nudge_start(&G.nudge, k); return 1; }
    if (k == K_UP) { G.hdrZone = 0; topnav_focus(); return 1; }
    if (k == K_DOWN) { if (G.items.n) { G.hdrZone = 0; sound_focus(); } else nudge_start(&G.nudge, k); return 1; }
    if (k == K_OK) { hdr_activate(G.hdrIdx); return 1; }
    if (k == K_BACK) return 0;
    return 1;
  }
  if (!G.items.n) { if (k == K_UP) { if (nh > 0) { G.hdrZone = 1; G.hdrIdx = 0; } else topnav_focus(); } return k != K_BACK; }
  int i0 = G.idx;
  if (k == K_RIGHT) G.idx = G.idx + 1 < G.items.n ? G.idx + 1 : G.idx;
  else if (k == K_LEFT) { if (G.idx > 0) G.idx--; }
  else if (k == K_DOWN) G.idx = G.idx + COLS < G.items.n ? G.idx + COLS : (G.items.n - 1 > G.idx && G.idx / COLS < (G.items.n - 1) / COLS ? G.items.n - 1 : G.idx);
  else if (k == K_UP) { if (G.idx - COLS >= 0) G.idx -= COLS; else if (nh > 0) { G.hdrZone = 1; G.hdrIdx = G.person ? G.personFilt : G.studio ? G.studioSort : 0; sound_focus(); return 1; } else { topnav_focus(); return 1; } }
  else if (k == K_OK) { open_it(&G.items.items[G.idx]); return 1; }
  else if (k == K_BACK) return 0;
  if (G.idx == i0) nudge_start(&G.nudge, k);
  return 1;
}

#define ROWH (CARD_H + 26.0f)
static float grid_top_y(void) { return (G.person && G.bio[0]) ? 278.0f : (hdr_count() > 0 || G.coll) ? 248.0f : 224.0f; }

static void logos_ahead(void) {
  static double at0; double now = app_now(); if (now - at0 < 0.5) return; at0 = now;
  for (int i = G.idx - COLS; i <= G.idx + COLS; i++) {
    if (i < 0 || i >= G.items.n) continue; char lu[512]; const Item *it = &G.items.items[i];
    const TmdbLoc *tl = tmdb_wanted(it->id) ? tmdb_loc(it->type, it->id, 1) : NULL;
    if (tl && tl->logo && tl->logo[0]) snprintf(lu, sizeof lu, "%s", tl->logo); else sb_logo_of(it, lu, sizeof lu);
    if (lu[0]) img_prefetch_pri(lu, 520, 175);
  }
}

static void tick(float dt) {
  coll_show(); logos_ahead();
  if (!G.person && !G.coll && !G.studio && tmdb_wanted(G.p.it.id)) {
    const TmdbLoc *L = tmdb_loc(G.p.it.type, G.p.it.id, 1);
    if (L && L->name && L->name[0] && !strstr(G.title, L->name)) sim_set_title(L->name);
  }
  if (!G.person && !G.coll && !G.studio && catGot && !simGot && catAt > 0 && app_now() - catAt > 2.5) { catAt = 0; sim_merge(); }
  if (G.pendTmdb) {
    if (app_now() - G.pendAt > 15) G.pendTmdb = 0;
    else for (int i = 0; i < G.items.n; i++) {
      const Coll *c = coll_get(G.ckey); if (!c) break;
      for (int k = 0; k < c->n; k++) if (c->part[k].tmdb == G.pendTmdb && c->part[k].id[0]) {
        Item it = G.items.items[i]; for (int q = 0; q < G.items.n; q++) if (!strcmp(G.items.items[q].id, c->part[k].id)) it = G.items.items[q];
        G.pendTmdb = 0; open_it(&it); return;
      }
      break;
    }
  }
  timer_tick(&G.ring.pop, dt); tween_tick(&G.gridY, dt); timer_tick(&G.fade, dt); nudge_tick(&G.nudge, dt);
  int row = G.idx / COLS; float y = row > 1 ? (row - 1) * ROWH : 0; tween_to(&G.gridY, -y, 0.3f, EASE_OUT);
  if (G.items.n) {
    int rtl = app_rtl(); float cx = 48 + 14 + (G.idx % COLS) * (CARD_W + CARD_GAP), cy = 16 + row * ROWH; if (rtl) cx = SB_W - cx - CARD_W;
    if (!G.ring.shown || G.ring.x != cx || G.ring.y != cy) { static double last; int pop = !G.ring.shown || focus_pops(&last); G.ring.x = cx; G.ring.y = cy; G.ring.shown = 1; if (pop) timer_start(&G.ring.pop, 0.2f); else G.ring.pop.on = 0; }
  }
}

static int origin(float *x, float *y) {
  if (topNav.active || G.hdrZone || G.idx >= G.items.n) return 0;
  int row = G.idx / COLS; float cx = 48 + 14 + (G.idx % COLS) * (CARD_W + CARD_GAP); if (app_rtl()) cx = SB_W - cx - CARD_W;
  *x = cx + CARD_W / 2; *y = grid_top_y() + G.gridY.v + 16 + row * ROWH + CARD_H / 2; return 1;
}
static void sim_focus(int i, int b) { (void)b; topNav.active = 0; G.hdrZone = 0; G.idx = i; }
static void hdr_focus(int i, int b) { (void)b; topNav.active = 0; G.hdrZone = 1; G.hdrIdx = i; }
static void hdr_click(int i, int b) { (void)b; topNav.active = 0; G.hdrZone = 1; G.hdrIdx = i; hdr_activate(i); }

static void draw(void) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float tx = rtl ? SB_W - 48.0f : 48.0f, maxTw = SB_W - 96.0f;

  /* Person portrait on leading side when available */
  if (G.person && G.photo[0]) {
    float pd = 96.0f, px = rtl ? SB_W - 48.0f - pd : 48.0f, py = 118.0f;
    GLuint pt = img_get_shaped(G.photo, (int)pd, (int)pd, (int)(pd / 2), 1);
    if (pt) gfx_image(pt, px, py, pd, pd, pd / 2, WHITE_A(255), 0, 0, 1, 1);
    else gfx_circle(px + pd / 2, py + pd / 2, pd / 2, DS_SURFACE_ELEV);
    gfx_ring(px, py, pd, pd, pd / 2, 1.5f, DS_HAIRLINE_STRONG);
    tx += rtl ? -(pd + 22.0f) : (pd + 22.0f);
    maxTw -= (pd + 22.0f);
  }

  text_draw(G.title, tx, 114, 42, 800, DS_TEXT_1, -0.8f, maxTw - 380.0f, al);
  if (G.sub[0]) text_draw(G.sub, tx, 166, 22, 500, DS_TEXT_2, 0, maxTw - 380.0f, al);
  if (G.person && G.bio[0]) {
    text_draw_wrapped(G.bio, tx, 198, maxTw - 380.0f, 2, 19, 400, WHITE_A(196), 0, al, 26.0f);
  }

  /* Collection Hub 2.0: watched progress bar + Play Next Unwatched CTA */
  if (G.coll && G.collTotal > 0) {
    char ptxt[64]; snprintf(ptxt, sizeof ptxt, "%d / %d %s", G.collWatched, G.collTotal, T("watched"));
    float barW = 260.0f, barX = rtl ? tx - barW : tx, barY = 204.0f;
    ds_progress(barX, barY + 6.0f, barW, 6.0f, (float)G.collWatched / (float)G.collTotal, ACC2 | 0xff000000u);
    text_draw(ptxt, rtl ? barX - 14.0f : barX + barW + 14.0f, barY - 2.0f, 18, 600, DS_TEXT_2, 0, 0, al);
    if (G.collNextIdx >= 0 && G.collNextIdx < G.items.n) {
      int foc = !topNav.active && G.hdrZone && G.hdrIdx == 0;
      const char *lbl = T("Play next unwatched");
      float ph = 46.0f, pw = 24.0f + 22.0f + 10.0f + text_width(lbl, 20, 700, 0) + 24.0f;
      float px = rtl ? 48.0f : SB_W - 48.0f - pw, py = 128.0f;
      hit_add(px, py, pw, ph, hdr_focus, hdr_click, 0, 0);
      gfx_rrect(px, py, pw, ph, ph / 2, foc ? ACC : DS_SURFACE_ELEV);
      gfx_ring(px, py, pw, ph, ph / 2, foc ? 2.0f : 1.0f, foc ? DS_FOCUS_RING : DS_HAIRLINE_STRONG);
      icon_draw("play", px + 20.0f, py + (ph - 20.0f) / 2, 20.0f, foc ? ACC_FG : DS_TEXT_1);
      text_draw(lbl, px + 48.0f, py + (ph - text_line_height(20)) / 2, 20, 700, foc ? ACC_FG : DS_TEXT_1, 0, 0, ALIGN_LEFT);
    }
  }

  /* Person (All/Cast/Crew) or Studio (Popular/Top Rated/Newest) header filter pills */
  if ((G.person && G.personAllN > 0) || (G.studio && (G.studioId > 0 || G.studioHub >= 0))) {
    static const char *const PF[3] = { "All", "Cast", "Crew" };
    static const char *const SF[3] = { "Popular", "Top rated", "Newest" };
    const char *const *LBS = G.person ? PF : SF;
    int curSel = G.person ? G.personFilt : G.studioSort;
    float px = rtl ? 48.0f : SB_W - 48.0f;
    float py = 128.0f, ph = 44.0f;
    for (int i = 0; i < 3; i++) {
      int k = rtl ? i : 2 - i;
      const char *lb = T(LBS[k]);
      float pw = text_width(lb, 20, 600, 0) + 40.0f;
      if (!rtl) px -= pw;
      int foc = !topNav.active && G.hdrZone && G.hdrIdx == k;
      int act = curSel == k;
      hit_add(px, py, pw, ph, hdr_focus, hdr_click, k, 0);
      gfx_rrect(px, py, pw, ph, ph / 2, foc ? ACC : act ? DS_SURFACE_HOVER : DS_SURFACE);
      gfx_ring(px, py, pw, ph, ph / 2, foc ? 2.0f : 1.0f, foc ? DS_FOCUS_RING : act ? DS_HAIRLINE_STRONG : DS_HAIRLINE);
      text_draw(lb, px + pw / 2, py + (ph - text_line_height(20)) / 2, 20, foc || act ? 700 : 500, foc ? ACC_FG : act ? DS_TEXT_1 : DS_TEXT_2, 0, 0, ALIGN_CENTER);
      if (rtl) px += pw + 10.0f; else px -= 10.0f;
    }
  }

  float top = grid_top_y();
  gfx_clip_push(34, top - 28, SB_W - 34, SB_H - top + 28);
  float fa = G.fade.on ? 1 - powf(1 - timer_x(&G.fade), 2) : 1; gfx_opacity_push(fa);
  gfx_offset_push(nudge_x(&G.nudge), nudge_y(&G.nudge) + top + G.gridY.v);
  if (G.loading) {
    double t = app_now() - G.loadT0; float in = (float)((t - 0.15) / 0.3); in = in < 0 ? 0 : in > 1 ? 1 : in;
    if (in > 0) { float W = 360, x0 = rtl ? SB_W - 48 - 40 - W : 48 + 40, ph = (float)fmod(t, 1.4) / 1.4f, e = ph * ph * (3 - 2 * ph), sw = W * 0.32f, sx = x0 - sw + (W + sw) * e;
      gfx_opacity_push(in); gfx_rrect(x0, 52, W, 3, 1.5f, WHITE_A(22));
      float l = sx < x0 ? x0 : sx, r = sx + sw > x0 + W ? x0 + W : sx + sw; if (r - l > 1) gfx_rrect(l, 52, r - l, 3, 1.5f, ACC); gfx_opacity_pop(); }
  }
  if (G.empty && !G.loading) text_draw(T("Nothing found."), rtl ? SB_W - 48 - 40 : 48 + 40, 40, 27, 400, WHITE_A(191), 0, 0, al);
  int fi = !topNav.active && !G.hdrZone && G.idx < G.items.n ? G.idx : -1; float hp = app_hold_progress();
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < G.items.n; i++) {
    if ((i == fi) != pass) continue;
    int row = i / COLS; float y = 16 + row * ROWH; if (y + G.gridY.v > SB_H - top || y + CARD_H + G.gridY.v < 0) continue;
    float x = 48 + 14 + (i % COLS) * (CARD_W + CARD_GAP); if (rtl) x = SB_W - x - CARD_W; unsigned long long lk = lift_key(&G, i);
    lift_begin(lk, pass, pass ? hp : 0, x, y, CARD_W, CARD_H, CARD_R);
    card_draw(&G.items.items[i], x, y, 0, 1, abs(row - G.idx / COLS) <= 2);
    if (G.coll && G.from[0] && !strcmp(G.items.items[i].id, G.from)) {
      const char *tf = T(strcmp(G.items.items[i].type, "series") ? "This film" : "This show"); float fs = 18, tw = text_width(tf, fs, 700, 0.2f), h = 34, w = 14 + 8 + 9 + tw + 14, px = rtl ? x + CARD_W - 12 - w : x + 12, py = y + 12;
      gfx_shadow(px, py + 4, w, h, h / 2, 14, BLACK_A(90)); gfx_rrect(px, py, w, h, h / 2, BLACK_A(165)); gfx_ring(px, py, w, h, h / 2, 1.2f, WHITE_A(44));
      gfx_circle(px + 14 + 4, py + h / 2, 4, ACC2 | 0xff000000u); text_draw(tf, px + 14 + 8 + 9, py + (h - text_line_height(fs)) / 2, fs, 700, WHITE_A(240), 0.2f, 0, ALIGN_LEFT);
    }
    if (pass && hp > 0) hold_trace_draw(x, y, CARD_W, CARD_H, CARD_R, ease_apply(EASE_IN_OUT, hp));
    lift_end(lk, x, y, CARD_W, CARD_H, CARD_R); hit_add(x, y, CARD_W, CARD_H, sim_focus, NULL, i, 0);
  }
  gfx_offset_pop(); gfx_opacity_pop(); gfx_clip_pop();
}
Screen simScreen = { enter, NULL, key, tick, draw, focused, open_it, NULL, origin };
