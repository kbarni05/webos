/* Unit tests for tmdb_providers() in src/core/tmdb.c (exact production code).
 * Tests:
 *   1. Series networks: Hulu PNG logo kept, FX .svg skipped, duplicate names filtered.
 *   2. Movie production_companies: exact streaming priority (Max != IMAX), raster logo priority.
 *   3. Movie tmdbIdHint > 0 skips /find/ and calls /movie/{id} directly.
 *   4. In-memory cache hit avoids duplicate requests.
 *   5. HTTP 500 triggers 60s error cooldown (returns 0, no retry spam).
 *   6. No API key returns 0 cleanly without queuing any request. */
#include "cJSON.h"
#include "core/net.h"
#include "core/store.h"
#include "core/i18n.h"
#include "core/app.h"
#include "core/httpd.h"
#include "platform/plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass, g_fail;
#define CHECK(cond, msg) do { \
  if (cond) { g_pass++; } \
  else { g_fail++; fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); } \
} while (0)

/* ---- Minimal stubs ---- */
static double g_now = 100.0;
static int g_nreq = 0;
static char g_last_path[256];
static NetCb g_last_cb;
static void *g_last_ud;

double app_now(void) { return g_now; }
const char *plat_data_dir(void) { return "."; }
const char *store_data_dir(void) { return "."; }
unsigned app_frame(void) { return 1; }
const char *i18n_lang(void) { return "hu"; }
const char *store_get(const char *k, const char *def) { (void)k; return def; }
void store_set(const char *k, const char *v) { (void)k; (void)v; }
void store_unset(const char *k) { (void)k; }
const char *T(const char *k) { return k; }
void httpd_set_key_handler(int (*fn)(const char *)) { (void)fn; }
unsigned char *net_fetch_sync_hdr(const char *url, const char *hdr, size_t *len, int *status, int ms) {
  (void)url; (void)hdr; (void)ms; if (len) *len = 0; if (status) *status = 0; return NULL;
}
unsigned net_get_hdr(const char *url, const char *hdr, NetCb cb, void *ud) {
  (void)hdr;
  g_nreq++;
  snprintf(g_last_path, sizeof g_last_path, "%s", url ? url : "");
  g_last_cb = cb;
  g_last_ud = ud;
  return (unsigned)g_nreq;
}
cJSON *net_json(const unsigned char *b) { return b ? cJSON_Parse((const char *)b) : NULL; }
void net_json_free(cJSON *j) { cJSON_Delete(j); }

#ifdef _WIN32
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#endif
/* Include production tmdb.c directly so static helpers and PV cache are tested verbatim */
#include "../../src/core/tmdb.c"

int main(void) {
  inited = 1;
  snprintf(apiBase, sizeof apiBase, "https://api.themoviedb.org/3");

  /* 1. No key -> returns 0 without queuing */
  key[0] = 0;
  TmdbProv out[TMDB_PROV_MAX];
  CHECK(tmdb_providers("series", "tt1111111", 0, out) == 0 && g_nreq == 0, "no key returns 0 cleanly");

  /* Set fake API key for remaining tests */
  snprintf(key, sizeof key, "testkey_0123456789abcdef012345");

  /* 2. Exact streaming match: IMAX != Max */
  CHECK(prov_is_streaming("Max") == 1, "Max is streaming");
  CHECK(prov_is_streaming("max") == 1, "max (case-insensitive) is streaming");
  CHECK(prov_is_streaming("IMAX") == 0, "IMAX must NOT match Max");
  CHECK(prov_is_streaming("Netflix") == 1, "Netflix is streaming");

  /* 3. Series networks: Hulu PNG kept, FX .svg skipped, duplicate Hulu filtered */
  {
    const char *json =
      "{\"networks\":["
      "{\"name\":\"FX\",\"logo_path\":\"/fx.svg\"},"
      "{\"name\":\"Hulu\",\"logo_path\":\"/hulu.png\"},"
      "{\"name\":\"hulu\",\"logo_path\":\"/hulu2.png\"}"
      "]}";
    cJSON *j = cJSON_Parse(json);
    int n = 0;
    memset(out, 0, sizeof out);
    pv_parse(j, 1, out, &n);
    cJSON_Delete(j);
    CHECK(n == 2, "series deduplicated to 2 (Hulu, FX)");
    CHECK(!strcmp(out[0].name, "Hulu") && strstr(out[0].logo, "/hulu.png") != NULL, "Hulu PNG logo prioritized first");
    CHECK(!strcmp(out[1].name, "FX") && out[1].logo[0] == 0, "FX SVG logo skipped (empty logo)");
  }

  /* 4. Movie tmdbIdHint skips /find/ and prioritizes Max over IMAX */
  {
    g_nreq = 0; g_last_path[0] = 0;
    int r = tmdb_providers("movie", "tt9999999", 438631, out);
    CHECK(r == -1 && g_nreq == 1, "movie with hint starts async request");
    CHECK(strstr(g_last_path, "/movie/438631") != NULL && strstr(g_last_path, "/find/") == NULL, "tmdbIdHint skips /find/");
    const char *body =
      "{\"production_companies\":["
      "{\"name\":\"IMAX\",\"logo_path\":\"/imax.png\"},"
      "{\"name\":\"Max\",\"logo_path\":\"/max.png\"},"
      "{\"name\":\"Legendary\",\"logo_path\":\"/leg.png\"}"
      "]}";
    g_last_cb(200, (const unsigned char *)body, strlen(body), g_last_ud);
    int n = tmdb_providers("movie", "tt9999999", 438631, out);
    CHECK(n == 3, "movie returns 3 providers");
    CHECK(!strcmp(out[0].name, "Max") && out[0].kind == PROV_STREAM, "Max prioritized as PROV_STREAM");
    CHECK(!strcmp(out[1].name, "IMAX") && out[1].kind == PROV_STUDIO, "IMAX stays PROV_STUDIO");
    CHECK(!strcmp(out[2].name, "Legendary") && out[2].kind == PROV_STUDIO, "Legendary included as PROV_STUDIO");
    CHECK(g_nreq == 1, "cache hit makes zero extra requests");
  }

  /* 5. HTTP 500 -> 60s error cooldown */
  {
    g_nreq = 0;
    int r = tmdb_providers("movie", "tt5555555", 999, out);
    CHECK(r == -1 && g_nreq == 1, "error-test request queued");
    g_last_cb(500, (const unsigned char *)"err", 3, g_last_ud);
    CHECK(tmdb_providers("movie", "tt5555555", 999, out) == 0 && g_nreq == 1, "cooldown prevents immediate retry");
    g_now += 61.0;
    CHECK(tmdb_providers("movie", "tt5555555", 999, out) == -1 && g_nreq == 2, "retries cleanly after 60s cooldown");
  }

  /* 6. watch/providers official square streaming icons take priority, normalize names, skip ad/channel variants */
  {
    g_nreq = 0; g_last_path[0] = 0;
    int r = tmdb_providers("movie", "tt8888888", 77777, out);
    CHECK(r == -1 && strstr(g_last_path, "append_to_response=watch/providers") != NULL, "requests watch/providers in single call");
    const char *body =
      "{\"production_companies\":[{\"name\":\"Prime Video\",\"logo_path\":\"/pv_word.png\"},{\"name\":\"MGM\",\"logo_path\":\"/mgm.png\"}],"
      "\"watch/providers\":{\"results\":{\"HU\":{\"flatrate\":["
      "{\"provider_name\":\"Amazon Prime Video\",\"logo_path\":\"/pv_icon.jpg\"},"
      "{\"provider_name\":\"Netflix Standard with Ads\",\"logo_path\":\"/nfx_ads.jpg\"},"
      "{\"provider_name\":\"HBO Max Amazon Channel\",\"logo_path\":\"/hbo_ch.jpg\"},"
      "{\"provider_name\":\"SkyShowtime\",\"logo_path\":\"/sky.png\"}"
      "]}}}}";
    g_last_cb(200, (const unsigned char *)body, strlen(body), g_last_ud);
    int n = tmdb_providers("movie", "tt8888888", 77777, out);
    CHECK(n == 3, "returns 3 deduped providers (Prime Video icon, SkyShowtime icon, MGM wordmark)");
    CHECK(!strcmp(out[0].name, "Prime Video") && out[0].kind == PROV_STREAM && out[0].isIcon == 1 && strstr(out[0].logo, "/w185/pv_icon.jpg") != NULL, "Prime Video official w185 square icon prioritized & normalized");
    CHECK(!strcmp(out[1].name, "SkyShowtime") && out[1].kind == PROV_STREAM && out[1].isIcon == 1 && strstr(out[1].logo, "/w185/sky.png") != NULL, "SkyShowtime official icon included, ad/channel variants skipped");
    CHECK(!strcmp(out[2].name, "MGM") && out[2].kind == PROV_STUDIO && out[2].isIcon == 0, "MGM studio kept as wordmark");
  }

  /* 7. Shared IMDb <-> TMDB ID cache skips /find/ on tmdb_providers() when already cached */
  {
    g_nreq = 0; g_last_path[0] = 0;
    tmdb_id_put("tt4242424", "tv", 1399);
    char kb[8] = "";
    CHECK(tmdb_id_get("tt4242424", "series", kb, sizeof kb) == 1399 && !strcmp(kb, "tv"), "tmdb_id_get returns cached tv id");
    int r = tmdb_providers("series", "tt4242424", 0, out);
    CHECK(r == -1 && g_nreq == 1, "providers with cached id starts async request");
    CHECK(strstr(g_last_path, "/tv/1399") != NULL && strstr(g_last_path, "/find/") == NULL, "shared ID cache skips /find/");
  }

  printf("tmdb_providers tests: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
