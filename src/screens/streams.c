/* The streams sheet: slides in from the right edge with OLED matte glass, editorial header,
   Refresh + Addon pills, full-width "Play best for this device" CTA, Sort & Filter controls,
   and cached per-row tech badge strips (Service/Cache, 4K, DV, HDR10, HEVC, Atmos/DD+, Lang, Source, Size). */
#include "screens/livehub.h"
#include "screens/player.h"
#include "screens/streams.h"
#include <SDL2/SDL.h>
#include "screens/sheet.h"
#include "core/app.h"
#include "core/best.h"
#include "core/keys.h"
#include "core/i18n.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/glass.h"
#include "ui/text.h"
#include "ui/icon.h"
#include "ui/widgets.h"
#include "ui/sound.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/hit.h"
#include "core/store.h"
#include "core/mkvpeek.h"
#include "core/hproxy.h"
#include "core/stremio.h"
#include "core/json.h"

#define MAXG 24
#define MAXCHIPS (MAXG + 4)
#define MAXITEMS 151
#define PER_ADDON 150
#define PER_ALL 60
#define STORE_MAX 1000
#define SW 980.0f
#define PADX 48.0f
#define LW (SW - 2 * PADX)
#define CHIPS_Y 178.0f
#define BEST_Y 248.0f
#define BEST_H 78.0f
#define CTRL_H 48.0f
#define LIST_PAD 10.0f
#define DS_MAX 12

enum { R_PLAIN, R_RESUME, R_BEST };
enum { QFB_4K = 1 << 0, QFB_1080P = 1 << 1, QFB_HDR = 1 << 2, QFB_INSTANT = 1 << 3, QFB_PREF = 1 << 4 };

typedef struct { char name[96]; Stream *items; int n; int resume; } Group;

/* Pre-parsed per-row spec badges (computed once inside rebuild(), zero per-frame reparsing) */
typedef struct {
  char res[12], hdr[12], vcodec[12], audio[28], source[12], service[18], lang[24], size[20];
  int dv, cached, p2p, seeds, sameRel, isPref, hasAny, mirrors;
  double mb;
  int resN;
} RowSpec;

static struct {
  int open, zone; /* 0 list, 1 addon chips, 2 watched pill, 3 Play best CTA, 4 Sort + multi-filter toggles */
  int ctrlIdx;    /* 0 = Sort, 1..nqb = multi-select filter toggle pills */
  unsigned qMask; /* active combinable QFB_* bitmask */
  unsigned qBtns[6]; int nqb; /* available filter toggle bits in row 3 */
  Tween x, op, out; int closing; SGlass glass;
  Group groups[MAXG]; int ng; unsigned tok; int loading; double t; char key[160];
  char type[16], id[SB_ID], vid[SB_VID], title[256], ep[400], epEyebrow[48], epTitle[256];
  int filter, chipIdx, sortMode; int chips[MAXCHIPS]; int nchips; QT chipsX;
  const Stream *items[MAXITEMS]; int itemGroup[MAXITEMS], kind[MAXITEMS], langMatch[MAXITEMS];
  RowSpec sp[MAXITEMS];
  int n, idx; QT listY; Nudge nudge; FPill pill;
  float itemH[MAXITEMS], itemY[MAXITEMS], headY[MAXITEMS]; int laid; double nwAt[MAXITEMS]; double enterAt;
  const Stream *seen[MAXITEMS]; int nseen;
  const Stream *bestPick; char bestSum[220]; char resumeSum[192];
  FPill chipPill; QT ulX, ulW; int ulOn;
  Tween phA, msgA, spA;
  int pend, asked; Tween leftA; char left[96], leftOld[96]; double leftAt;
  double restAt; int restKey; int holding, swelled; double holdAt; int info; Tween infoK; QT infoY;
  float infoH, infoW, infoFrom[4], infoTo[4]; Stream infoCopy; int infoHas, infoKind; SGlass pglass;
  char peekUrl[SB_URL_MAX]; int peekDone; MkvPeek peek;
  char nm[MAXITEMS][600];
  int total, prefTotal, uhdTotal, fhdTotal, hdrTotal, cachedTotal, chipsLaid;
  char chLbl[MAXCHIPS][120], chCnt[MAXCHIPS][12]; float chW[MAXCHIPS]; unsigned chLg;
} S;

int streams_open(void) { return S.open; }

static float ctrl_y(void) {
  float y = S.nchips > 1 ? CHIPS_Y + 66.0f : CHIPS_Y;
  if (S.bestPick) y += BEST_H + 12.0f;
  return y;
}
static float clip_y(void) {
  float y = ctrl_y();
  if (S.total > 0) y += CTRL_H + 34.0f;
  return y;
}

static void parse_spec(const Stream *st, int isResume, RowSpec *o) {
  memset(o, 0, sizeof *o);
  if (!st) return;
  char raw[2048]; best_stream_info(st, raw, sizeof raw);
  const char *r = best_res_of(raw);
  snprintf(o->res, sizeof o->res, "%s", !strcmp(r, "4K") ? "4K UHD" : r);
  o->resN = !strcmp(r, "4K") ? 2160 : !strcmp(r, "1440p") ? 1440 : !strcmp(r, "1080p") ? 1080 : !strcmp(r, "720p") ? 720 : !strcmp(r, "SD") ? 480 : 0;

  char hdrAll[32] = ""; best_hdr_of(raw, hdrAll, sizeof hdrAll);
  if (strstr(hdrAll, "DV")) o->dv = 1;
  if (strstr(hdrAll, "HDR10+")) snprintf(o->hdr, sizeof o->hdr, "HDR10+");
  else if (strstr(hdrAll, "HDR10")) snprintf(o->hdr, sizeof o->hdr, "HDR10");
  else if (strstr(hdrAll, "HLG")) snprintf(o->hdr, sizeof o->hdr, "HLG");
  else if (strstr(hdrAll, "HDR")) snprintf(o->hdr, sizeof o->hdr, "HDR");

  snprintf(o->vcodec, sizeof o->vcodec, "%s", best_vcodec_of(raw));
  best_audio_of(raw, o->audio, sizeof o->audio);
  snprintf(o->source, sizeof o->source, "%s", best_source_of(raw));

  o->p2p = st->p2p;
  o->cached = best_stream_cached(st);
  o->seeds = st->p2p ? best_seeds_of(st) : -1;
  if (st->p2p) {
    if (o->seeds >= 0) snprintf(o->service, sizeof o->service, "P2P · %d", o->seeds);
    else snprintf(o->service, sizeof o->service, "P2P");
  } else {
    snprintf(o->service, sizeof o->service, "%s", best_service_of(st));
  }

  int lm = isResume ? 0 : best_lang_match(st, o->lang, sizeof o->lang);
  o->isPref = (lm & BEST_LM_PREF) != 0;
  o->sameRel = !strcmp(S.type, "series") && !isResume && best_show_affinity(S.id, st) >= 200;

  o->mb = best_stream_mb(st);
  if (o->mb >= 1024.0) snprintf(o->size, sizeof o->size, "%.2f GB", o->mb / 1024.0);
  else if (o->mb > 0) snprintf(o->size, sizeof o->size, "%.0f MB", o->mb);

  o->hasAny = o->res[0] || o->dv || o->hdr[0] || o->vcodec[0] || o->audio[0] || o->source[0] || o->service[0] || o->lang[0] || o->size[0];
}

static void build_best_summary(const Stream *st, char *out, size_t cap) {
  RowSpec sp; parse_spec(st, 0, &sp);
  size_t o = 0; out[0] = 0;
  #define BADD(s_) do { if ((s_) && (s_)[0] && o + 6 < cap) o += (size_t)snprintf(out + o, cap - o, "%s%s", o ? " \xc2\xb7 " : "", (s_)); } while (0)
  BADD(sp.res[0] ? sp.res : "");
  BADD(sp.vcodec);
  if (sp.dv) BADD("Dolby Vision");
  BADD(sp.hdr);
  BADD(sp.audio);
  BADD(sp.service);
  BADD(sp.lang);
  BADD(sp.size);
  #undef BADD
}

static void count_redo(void) {
  int n = 0, pn = 0, u4 = 0, fhd = 0, hdr = 0, ca = 0;
  char tag[12]; int hasPref = best_pref_lang_tag(tag, sizeof tag)[0] != 0;
  for (int g = 0; g < S.ng; g++) if (!S.groups[g].resume) {
    n += S.groups[g].n;
    for (int i = 0; i < S.groups[g].n; i++) {
      const Stream *st = &S.groups[g].items[i];
      if (hasPref && (best_lang_match(st, NULL, 0) & BEST_LM_PREF)) pn++;
      int r = best_stream_res(st);
      if (r >= 2160) u4++; else if (r == 1080) fhd++;
      char hb[32], info[1024]; best_stream_info(st, info, sizeof info); best_hdr_of(info, hb, sizeof hb);
      if (hb[0]) hdr++;
      if (best_stream_cached(st)) ca++;
    }
  }
  S.total = n; S.prefTotal = pn; S.uhdTotal = u4; S.fhdTotal = fhd; S.hdrTotal = hdr; S.cachedTotal = ca; S.chipsLaid = 0;
}
static int count(void) { return S.total; }
static void groups_clear(void) { for (int g = 0; g < S.ng; g++) free(S.groups[g].items); memset(S.groups, 0, sizeof S.groups); S.ng = 0; S.bestPick = NULL; S.bestSum[0] = 0; count_redo(); }

static void render_chips(void) {
  S.chipsLaid = 0;
  int curG = S.chipIdx < S.nchips ? S.chips[S.chipIdx] : -1;
  S.nchips = 0;
  S.chips[S.nchips++] = -7; /* Refresh button */
  S.chips[S.nchips++] = -1; /* All addons */
  for (int g = 0; g < S.ng && S.nchips < MAXCHIPS; g++) if (S.groups[g].n && !S.groups[g].resume) S.chips[S.nchips++] = g;
  int k = 1; for (int i = 0; i < S.nchips; i++) if (S.chips[i] == curG) { k = i; break; }
  S.chipIdx = k;
  if (S.filter >= 0 && (S.filter >= S.ng || !S.groups[S.filter].n)) { S.filter = -1; S.chipIdx = 1; }
}

static void rebuild_qbtns(void) {
  int n = 0;
  if (S.uhdTotal > 0) S.qBtns[n++] = QFB_4K;
  if (S.fhdTotal > 0) S.qBtns[n++] = QFB_1080P;
  if (S.hdrTotal > 0) S.qBtns[n++] = QFB_HDR;
  if (S.cachedTotal > 0 && S.cachedTotal < S.total) S.qBtns[n++] = QFB_INSTANT;
  if (S.prefTotal > 0) S.qBtns[n++] = QFB_PREF;
  S.nqb = n;
  unsigned avail = 0;
  for (int i = 0; i < n; i++) avail |= S.qBtns[i];
  S.qMask &= avail;
  if (S.ctrlIdx > n) S.ctrlIdx = n;
}

static int stream_matches_qf(const RowSpec *sp) {
  unsigned m = S.qMask;
  if (!m) return 1;
  if ((m & QFB_4K) && sp->resN < 2160) return 0;
  if ((m & QFB_1080P) && sp->resN != 1080) return 0;
  if ((m & QFB_HDR) && !sp->dv && !sp->hdr[0]) return 0;
  if ((m & QFB_INSTANT) && !sp->cached) return 0;
  if ((m & QFB_PREF) && !sp->isPref) return 0;
  return 1;
}

static void qbit_label(unsigned bit, char *out, size_t cap) {
  if (bit == QFB_4K) snprintf(out, cap, "4K");
  else if (bit == QFB_1080P) snprintf(out, cap, "1080p");
  else if (bit == QFB_HDR) snprintf(out, cap, "HDR/DV");
  else if (bit == QFB_INSTANT) snprintf(out, cap, "%s", T("Instant"));
  else if (bit == QFB_PREF) { char tag[12] = ""; best_pref_lang_tag(tag, sizeof tag); snprintf(out, cap, "%s", tag[0] ? tag : "HUN"); }
  else out[0] = 0;
}

static int was_seen(const Stream *s) { for (int i = 0; i < S.nseen; i++) if (S.seen[i] == s) return 1; return 0; }

static void rebuild(void) {
  const Stream *sel = S.idx < S.n ? S.items[S.idx] : NULL; int selKind = S.idx < S.n ? S.kind[S.idx] : 0; double now = app_now();
  const Stream *oldItems[MAXITEMS]; int oldKind[MAXITEMS]; double oldNwAt[MAXITEMS]; int oldN = S.n < MAXITEMS ? S.n : MAXITEMS;
  if (oldN > 0) { memcpy(oldItems, S.items, (size_t)oldN * sizeof *oldItems); memcpy(oldKind, S.kind, (size_t)oldN * sizeof *oldKind); memcpy(oldNwAt, S.nwAt, (size_t)oldN * sizeof *oldNwAt); }

  rebuild_qbtns();

  /* Collect all candidate plain streams for "Play best for this device" (across active addon filter) */
  const Stream *allPlain[STORE_MAX]; int nPlain = 0;
  for (int g = 0; g < S.ng; g++) {
    if (!S.groups[g].n || S.groups[g].resume) continue;
    if (S.filter >= 0 && g != S.filter) continue;
    for (int i = 0; i < S.groups[g].n && nPlain < STORE_MAX; i++) allPlain[nPlain++] = &S.groups[g].items[i];
  }
  S.bestPick = NULL; S.bestSum[0] = 0;
  if (nPlain > 0) {
    BestRate br; memset(&br, 0, sizeof br);
    best_set_show_ctx(!strcmp(S.type, "series") ? S.id : NULL);
    const Stream *b = best_pick(allPlain, nPlain, best_dur(sb_meta_cached(S.type, S.id), S.type), NULL, -1, &br);
    best_set_show_ctx(NULL);
    if (!b) b = allPlain[0]; /* fallback so Play Best CTA always works even on unusual streams */
    S.bestPick = b;
    build_best_summary(b, S.bestSum, sizeof S.bestSum);
    if (!S.bestSum[0] && br.sum[0]) snprintf(S.bestSum, sizeof S.bestSum, "%s", br.sum);
  }

  /* Build visible list with cross-addon release deduplication in "All" view (preferring cached & preferred-lang copies) */
  static char dedupKeys[MAXITEMS][80];
  int n = 0; double nw[MAXITEMS];
  int doDedup = S.filter < 0;
  for (int g = 0; g < S.ng && n < MAXITEMS - 1; g++) {
    if (!S.groups[g].n) continue;
    if (S.filter >= 0 && g != S.filter) continue;
    if (S.qMask != 0 && S.groups[g].resume) continue;
    int groupCap = (S.filter >= 0 || S.sortMode != 0 || S.qMask != 0) ? S.groups[g].n : (S.groups[g].n < PER_ALL ? S.groups[g].n : PER_ALL);
    int addedInG = 0;
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i < S.groups[g].n && n < MAXITEMS - 1 && addedInG < groupCap; i++) {
        const Stream *s = &S.groups[g].items[i];
        RowSpec sp; parse_spec(s, S.groups[g].resume, &sp);
        if (!S.groups[g].resume && !stream_matches_qf(&sp)) continue;
        if (S.groups[g].resume ? (pass == 1) : (pass == 0 ? !sp.isPref : sp.isPref)) continue;
        char dkey[80] = "";
        if (doDedup && !S.groups[g].resume) {
          best_dedup_key(s, dkey, sizeof dkey);
          if (dkey[0]) {
            int dupAt = -1;
            for (int d = 0; d < n; d++) {
              if (S.kind[d] == R_PLAIN && dedupKeys[d][0] && !strcmp(dedupKeys[d], dkey)) { dupAt = d; break; }
            }
            if (dupAt >= 0) {
              /* Prefer cached over uncached/P2P when merging duplicate releases across addons */
              if (sp.cached && !S.sp[dupAt].cached) {
                int m = S.sp[dupAt].mirrors + 1;
                S.items[dupAt] = s; S.itemGroup[dupAt] = g; S.sp[dupAt] = sp; S.sp[dupAt].mirrors = m; S.sp[dupAt].hasAny = 1;
                S.langMatch[dupAt] = (sp.isPref ? BEST_LM_PREF : 0) | (strstr(sp.lang, "DUAL") ? BEST_LM_DUAL : 0);
              } else {
                S.sp[dupAt].mirrors++;
                S.sp[dupAt].hasAny = 1;
              }
              continue;
            }
          }
        }
        snprintf(dedupKeys[n], sizeof dedupKeys[n], "%s", dkey);
        S.items[n] = s; S.itemGroup[n] = g; S.kind[n] = S.groups[g].resume ? R_RESUME : R_PLAIN;
        S.langMatch[n] = (sp.isPref ? BEST_LM_PREF : 0) | (strstr(sp.lang, "DUAL") ? BEST_LM_DUAL : 0);
        S.sp[n] = sp;
        nw[n] = was_seen(s) ? 0 : now;
        n++; addedInG++;
      }
    }
  }

  /* Cross-addon sort for plain rows (1 = Quality, 2 = Smallest) */
  if (S.sortMode != 0 && n > 1) {
    int start = 0; while (start < n && S.kind[start] != R_PLAIN) start++;
    for (int i = start + 1; i < n; i++) {
      const Stream *si = S.items[i]; int ig = S.itemGroup[i], ik = S.kind[i], il = S.langMatch[i];
      RowSpec isp = S.sp[i]; double inw = nw[i];
      int j = i - 1;
      while (j >= start) {
        int before = 0;
        const RowSpec *jsp = &S.sp[j];
        if (S.sortMode == 1) {
          if (isp.isPref != jsp->isPref) before = isp.isPref > jsp->isPref;
          else if (isp.resN != jsp->resN) before = isp.resN > jsp->resN;
          else if (isp.cached != jsp->cached) before = isp.cached > jsp->cached;
          else if ((isp.dv || isp.hdr[0]) != (jsp->dv || jsp->hdr[0])) before = (isp.dv || isp.hdr[0]) > (jsp->dv || jsp->hdr[0]);
          else before = isp.mb > jsp->mb;
        } else {
          int ai = isp.mb > 0, aj = jsp->mb > 0;
          if (ai != aj) before = ai > aj;
          else if (ai && isp.mb != jsp->mb) before = isp.mb < jsp->mb;
          else before = isp.resN > jsp->resN;
        }
        if (!before) break;
        S.items[j + 1] = S.items[j]; S.itemGroup[j + 1] = S.itemGroup[j]; S.kind[j + 1] = S.kind[j];
        S.langMatch[j + 1] = S.langMatch[j]; S.sp[j + 1] = S.sp[j]; nw[j + 1] = nw[j];
        j--;
      }
      S.items[j + 1] = si; S.itemGroup[j + 1] = ig; S.kind[j + 1] = ik;
      S.langMatch[j + 1] = il; S.sp[j + 1] = isp; nw[j + 1] = inw;
    }
  }

  for (int i = 0; i < n; i++) {
    if (nw[i] == 0) {
      int k = -1; for (int j = 0; j < oldN; j++) if (oldItems[j] == S.items[i] && oldKind[j] == S.kind[i]) { k = j; break; }
      S.nwAt[i] = k >= 0 ? oldNwAt[k] : 0;
    } else S.nwAt[i] = nw[i];
  }
  S.n = n; S.nseen = 0; for (int i = 0; i < n && S.nseen < MAXITEMS; i++) S.seen[S.nseen++] = S.items[i];
  int k = -1; if (sel) for (int i = 0; i < S.n; i++) if (S.items[i] == sel && S.kind[i] == selKind) k = i;
  S.idx = k >= 0 ? k : (S.idx < S.n ? S.idx : (S.n ? S.n - 1 : 0)); S.laid = 0;
  if (S.n == 0 && S.total > 0 && S.zone == 0) { S.zone = 4; S.ctrlIdx = S.qMask && S.nqb > 0 ? 1 : 0; }
}

static void add(const Stream *arr, int n, int gIdx, const char *gName, int resume) {
  if (gIdx >= MAXG) return; Group *g = &S.groups[gIdx]; if (gIdx >= S.ng) S.ng = gIdx + 1; if (!g->name[0]) snprintf(g->name, sizeof g->name, "%s", gName ? gName : T("Addon")); g->resume = resume;
  int kept = 0; for (int i = 0; i < S.ng; i++) kept += S.groups[i].n;
  int k = n < PER_ADDON - g->n ? n : PER_ADDON - g->n; if (k > STORE_MAX - kept) k = STORE_MAX - kept;
  if (k > 0) {
    Stream *ni = realloc(g->items, (size_t)(g->n + k) * sizeof *g->items);
    if (ni) { g->items = ni; memcpy(g->items + g->n, arr, (size_t)k * sizeof *arr); g->n += k; }
  }
  count_redo();
  if (S.open) { render_chips(); rebuild(); }
}

static void on_part(StreamGroup *g, int gi, void *ud) { if ((unsigned)(uintptr_t)ud == S.tok) add(g->items, g->n, gi + 1, g->name, 0); free(g->items); }
static void on_any(int pending, int cnt, void *ud) { if ((unsigned)(uintptr_t)ud != S.tok) return; S.pend = pending; S.asked = cnt; }
static void on_done(int total, void *ud) { (void)total; if ((unsigned)(uintptr_t)ud != S.tok) return; S.loading = 0; if (S.open) rebuild(); }

static int key(int k);
static void tick(float dt);
static void draw(void);
static Screen *sUnder;
static int overP;
static double overPos = -1.0;
static Screen sheet = { NULL, NULL, key, tick, draw, NULL, NULL, NULL };
static float sheet_x(void) { return app_rtl() ? 0 : SB_W - SW; }
static char emptyNote[200];
void streams_empty_note(const char *t) { snprintf(emptyNote, sizeof emptyNote, "%s", t ? t : ""); }

static void split_ep_header(const char *epLabel) {
  S.epEyebrow[0] = 0; S.epTitle[0] = 0;
  if (!epLabel || !*epLabel) return;
  /* Expects "S1 · E1  ·  Episode Title" or "Year  Runtime" */
  const char *sep = strstr(epLabel, "  \xc2\xb7  ");
  if (sep && strchr(S.vid, ':')) {
    snprintf(S.epEyebrow, sizeof S.epEyebrow, "%.*s", (int)(sep - epLabel), epLabel);
    snprintf(S.epTitle, sizeof S.epTitle, "%s", sep + 6);
  }
}

static void streams_reload_now(void) {
  S.t = app_now(); S.n = 0; S.idx = 0; S.nseen = 0; groups_clear();
  S.filter = -1; S.qMask = 0; S.nqb = 0; S.chipIdx = 1; S.nchips = 0; S.tok++; S.loading = 1;
  qt_set(&S.chipsX, 0); qt_set(&S.listY, 0);
  Stream r; if (sb_resume_stream(S.id, S.vid, &r)) {
    Stream x = r; snprintf(x.name, sizeof x.name, "%s", T("Resume last stream"));
    build_best_summary(&r, S.resumeSum, sizeof S.resumeSum);
    add(&x, 1, 0, T("Last used"), 1);
  } else { render_chips(); rebuild(); }
  S.pend = S.asked = 0; S.left[0] = S.leftOld[0] = 0; tween_set(&S.leftA, 0);
  sb_streams_ex(S.type, S.vid, on_part, on_done, on_any, (void *)(uintptr_t)S.tok);
}

void streams_show(const char *type, const char *id, const char *vid, const char *title, const char *epLabel) {
  emptyNote[0] = 0;
  /* Sync preferred audio/subs languages into best.c so "Play best for this device" always matches user language */
  { char pa[16]; best_pref_lang_code(pa, sizeof pa); best_set_langs(pa, store_get("subsLang", "")); }
  char k[160]; snprintf(k, sizeof k, "%s|%s", type, vid);
  float cur = S.closing ? S.out.v : S.open ? S.op.v : 0; S.open = 1; S.closing = 0; S.zone = 0; if (app_overlay != &sheet) sUnder = app_overlay; app_overlay = &sheet;
  if (cur < 0.01f) { tween_set(&S.op, 0); tween_set(&S.x, 48); tween_set(&S.phA, 1); tween_set(&S.msgA, 0); tween_set(&S.spA, 1); Uint32 b0 = SDL_GetTicks(); sglass_bake(&S.glass, sheet_x(), 0, SW, SB_H); fpill_snap(&S.pill); S.enterAt = app_now() + (SDL_GetTicks() - b0) / 1000.0 + 0.06; }
  else tween_set(&S.op, cur);
  tween_to(&S.op, 1, 0.2f, EASE_CSS_EASEOUT); tween_to(&S.x, 0, 0.26f, EASE_CSS_EASEOUT);
  snprintf(S.title, sizeof S.title, "%s", title ? title : ""); snprintf(S.ep, sizeof S.ep, "%s", epLabel ? epLabel : "");
  snprintf(S.type, sizeof S.type, "%s", type); snprintf(S.id, sizeof S.id, "%s", id); snprintf(S.vid, sizeof S.vid, "%s", vid);
  split_ep_header(epLabel);
  int isLive = !strcmp(type, "events") || !strcmp(type, "event") || !strcmp(type, "sport") || !strcmp(type, "sports") || !strcmp(type, "live") || !strcmp(type, "tv") || !strcmp(type, "channel");
  if (!strcmp(k, S.key) && (S.loading || (!isLive && S.ng && S.total > 0 && app_now() - S.t < 120))) { render_chips(); rebuild(); return; }
  snprintf(S.key, sizeof S.key, "%s", k);
  S.sortMode = atoi(store_get("streamsSortMode", "0")) % 3; if (S.sortMode < 0) S.sortMode = 0;
  streams_reload_now();
}
void streams_show_over_player_ex(const char *type, const char *id, const char *vid, const char *title, const char *epLabel, double resumePos) {
  overP = 1; overPos = resumePos;
  streams_show(type, id, (vid && *vid) ? vid : id, title, epLabel);
}
void streams_show_over_player(const char *type, const char *id, const char *title) { streams_show_over_player_ex(type, id, id, title, NULL, -1.0); }
int streams_over_player(void) { return overP && S.open; }
void streams_over_frame(float dt) { if (!overP) return; tick(dt); float a = S.closing ? S.out.v : S.open ? S.op.v : 0; if (!S.open && a <= 0.001f) { overP = 0; overPos = -1.0; return; }
  float k = overPos >= 0.0 ? 1.0f : 0.88f;
  if (k < 0.999f) gfx_scale_push(k, k, app_rtl() ? 0 : SB_W, SB_H / 2);
  draw();
  if (k < 0.999f) gfx_scale_pop(); }
int streams_over_key(int k) { return key(k); }
void streams_close(int instant) {
  if (!S.open && !instant) return; S.open = 0; if (app_overlay == &sheet) app_overlay = sUnder; sUnder = NULL; S.info = 0; S.holding = 0; tween_set(&S.infoK, 0);
  if (instant) { S.closing = 0; overP = 0; overPos = -1.0; tween_set(&S.op, 0); sglass_free(&S.glass); sglass_free(&S.pglass); return; }
  S.closing = 1; app_occluder_drop(); tween_set(&S.out, S.op.v); tween_to(&S.out, 0, 0.18f, EASE_IN_OUT); tween_to(&S.x, 32, 0.2f, EASE_CSS_EASEOUT);
}

static void play_stream(const Stream *s) {
  if (!s) return;
  if (overP && player_open()) {
    double rp = overPos;
    streams_close(0);
    if (rp >= 0.0) {
      player_play_at(s, S.type, S.id, S.vid, rp);
      return;
    }
    hub_close(); player_zap_begin(); player_quiet_next();
  }
  app_play(s, S.type, S.id, S.vid, 0);
}
static void play(int i) { if (i < 0 || i >= S.n) return; fpill_press(&S.pill); play_stream(S.items[i]); }

/* ---- details + MKV track peek modal ---- */
#define INFO_PAD 36.0f
#define INFO_M 64.0f
static const char *INFO_LBL[3] = { "Name", "Description", "File" };
static const char *info_text(const Stream *s, int i) { return i == 0 ? s->name : i == 1 ? s->title : s->filename; }
static const char *info_title(void) {
  if (S.infoKind == R_RESUME) return T("Resume last stream");
  if (S.infoKind == R_BEST) return T("Play best for this device");
  return T("Stream details");
}
static void info_sub(const Stream *s, char *out, size_t cap) {
  char sum[220]; build_best_summary(s, sum, sizeof sum);
  snprintf(out, cap, "%s%s%s", s->addon, s->addon[0] && sum[0] ? "  \xc2\xb7  " : "", sum);
}
static void peek_format(const MkvPeek *pk, char *out, size_t cap) {
  if (!out || !cap) return;
  size_t o = 0; out[0] = 0;
  #define PADD(...) do { if (o + 1 < cap) { int _w = snprintf(out + o, cap - o, __VA_ARGS__); if (_w > 0) o += (size_t)_w < cap - o ? (size_t)_w : cap - o - 1; } } while (0)
  if (pk->vcodec[0] || pk->container[0] || pk->width > 0) {
    char dim[32] = "", dv[48] = "";
    if (pk->width > 0 && pk->height > 0) snprintf(dim, sizeof dim, " %dx%d", pk->width, pk->height);
    if (pk->dvProfile > 0) snprintf(dv, sizeof dv, " \xc2\xb7 Dolby Vision P%d%s", pk->dvProfile, pk->dvEl ? " (EL)" : "");
    else if (pk->hdr[0]) snprintf(dv, sizeof dv, " \xc2\xb7 %s", pk->hdr);
    PADD("%s: %s%s%s%s%s\n", T("Video"),
         pk->container[0] ? pk->container : "", pk->container[0] && pk->vcodec[0] ? " \xc2\xb7 " : "",
         pk->vcodec, dim, dv);
  }
  if (pk->naudio > 0 && o + 16 < cap) {
    PADD("%s: ", T("Audio"));
    for (int i = 0; i < pk->naudio && o + 16 < cap; i++) PADD("%s%s", i ? " \xc2\xb7 " : "", pk->audio[i]);
    PADD("\n");
  }
  if (pk->nsubs > 0 && o + 16 < cap) {
    PADD("%s: ", T("Subtitles"));
    for (int i = 0; i < pk->nsubs && o + 12 < cap; i++) {
      if (pk->subCodecs[i][0]) PADD("%s%s (%s)", i ? ", " : "", pk->subs[i], pk->subCodecs[i]);
      else PADD("%s%s", i ? ", " : "", pk->subs[i]);
    }
  }
  #undef PADD
  while (o > 0 && out[o - 1] == '\n') out[--o] = 0;
}
static float lines_w(const char *t, int px, int wt) { float m = 0; char b[600]; const char *p = t;
  while (*p) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); if (l >= sizeof b) l = sizeof b - 1; memcpy(b, p, l); b[l] = 0; float w = text_width(b, px, wt, 0); if (w > m) m = w; if (!e) break; p = e + 1; }
  return m; }
static float info_measure(const Stream *s, float w) {
  char sub[320]; info_sub(s, sub, sizeof sub); float h = text_line_height(30) + 8 + text_wrap_count(sub, w, 3, 24, 600, 0) * 32.0f;
  if (S.peekUrl[0]) {
    if (!S.peekDone) h += 24 + text_line_height(21) + 6 + 34.0f;
    else if (S.peek.state == 1) { char pt[512]; peek_format(&S.peek, pt, sizeof pt); if (pt[0]) h += 24 + text_line_height(21) + 6 + text_wrap_count(pt, w, 12, 24, 600, 0) * 34.0f; }
  }
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (!t[0]) continue; h += 26 + text_line_height(21) + 6 + text_wrap_count(t, w, 80, 26, 400, 0) * 36.0f; }
  return h; }
static void info_open(void) {
  if (S.idx >= S.n) return; S.infoCopy = *S.items[S.idx]; S.infoHas = 1; S.infoKind = S.kind[S.idx]; const Stream *s = &S.infoCopy; S.info = 1; qt_set(&S.infoY, 0);
  S.peekUrl[0] = 0; S.peekDone = 0; memset(&S.peek, 0, sizeof S.peek);
  if (s->url[0] && !strncmp(s->url, "http", 4) && !strstr(s->url, ".m3u8")) {
    if (s->hdrs[0] || s->rhdrs[0]) hproxy_url(s->url, s->hdrs, s->rhdrs, S.peekUrl, sizeof S.peekUrl);
    else snprintf(S.peekUrl, sizeof S.peekUrl, "%s", s->url);
    mkv_peek_start(S.peekUrl);
    if (mkv_peek_get(S.peekUrl, &S.peek) && S.peek.state != 0) S.peekDone = 1;
  }
  char sub[320]; info_sub(s, sub, sizeof sub); float nat = fmaxf(text_width(info_title(), 30, 700, -0.2f), lines_w(sub, 24, 600));
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (t[0]) nat = fmaxf(nat, lines_w(t, 26, 400)); }
  float cw = clampf(ceilf(nat) + 2, 560, LW - 2 * INFO_PAD); S.infoW = cw; S.infoH = info_measure(s, cw);
  float pw = cw + 2 * INFO_PAD, ph = clampf(S.infoH + 2 * INFO_PAD, 180, SB_H - 2 * INFO_M);
  float rowY = clip_y() + LIST_PAD + S.listY.v + S.itemY[S.idx], py = clampf(rowY + S.itemH[S.idx] / 2 - ph / 2, INFO_M, SB_H - INFO_M - ph), rx = app_rtl() ? LW - pw : 0;
  S.infoFrom[0] = 0; S.infoFrom[1] = rowY; S.infoFrom[2] = LW; S.infoFrom[3] = S.itemH[S.idx];
  S.infoTo[0] = rx; S.infoTo[1] = py; S.infoTo[2] = pw; S.infoTo[3] = ph;
  sglass_bake(&S.pglass, sheet_x() + PADX + rx, py, pw, ph);
  tween_to(&S.infoK, 1, 0.34f, EASE_ROW); }
static void info_close(void) { S.info = 0; tween_to(&S.infoK, 0, 0.26f, EASE_ROW); }

static int is_ep_list(void) { return S.ep[0] && strchr(S.vid, ':') != NULL; }
static Item ep_item(void) { Item it; memset(&it, 0, sizeof it); snprintf(it.id, sizeof it.id, "%s", S.id); snprintf(it.type, sizeof it.type, "%s", S.type); snprintf(it.videoId, sizeof it.videoId, "%s", S.vid); it.ep = 1; return it; }
static void ep_toggle(void) { Item it = ep_item(); sound_play(SND_TOGGLE); lib_toggle_watched(&it, js_arr(sb_meta_cached(S.type, S.id), "videos")); app_refresh_boards(); if (SCR == SCR_DETAIL) { extern void detail_refresh_watched(void); detail_refresh_watched(); } }
static void ep_act(int a, int b) { (void)a; (void)b; S.zone = 2; ep_toggle(); }

static void cycle_sort(void) {
  S.sortMode = (S.sortMode + 1) % 3;
  char sm[4]; snprintf(sm, sizeof sm, "%d", S.sortMode); store_set("streamsSortMode", sm);
  S.idx = 0; S.enterAt = app_now(); sound_play(SND_TOGGLE); rebuild();
}
static void toggle_qbit(unsigned bit) {
  if (S.qMask & bit) S.qMask &= ~bit;
  else {
    /* 4K and 1080p are mutually exclusive resolutions; all other flags combine freely */
    if (bit == QFB_4K) S.qMask &= ~QFB_1080P;
    else if (bit == QFB_1080P) S.qMask &= ~QFB_4K;
    S.qMask |= bit;
  }
  S.idx = 0; S.enterAt = app_now(); sound_play(SND_TOGGLE); rebuild();
}

static int key(int k) {
  if (!S.open) { if (app_overlay == &sheet) app_overlay = sUnder; sUnder = NULL; S.zone = 0; return -1; }
  if (S.info) { float mx = S.infoH - (S.infoTo[3] - 2 * INFO_PAD); if (mx < 0) mx = 0;
    if (k == K_BACK || k == K_OK || k == K_LEFT || k == K_RIGHT) info_close();
    else if (k == K_DOWN || k == K_UP) { float to = S.infoY.to + (k == K_DOWN ? 160 : -160); to = to < 0 ? 0 : to > mx ? mx : to; if (to == S.infoY.to) info_close(); else qt_to(&S.infoY, to, 0.24f); }
    return 1; }
  if (S.zone == 2) { /* Watched pill */
    if (k == K_OK) ep_toggle();
    else if (k == K_DOWN) { S.zone = S.nchips > 1 ? 1 : (S.bestPick ? 3 : (S.total > 0 ? 4 : 0)); sound_focus(); }
    else if (k == K_BACK || k == K_LEFT) streams_close(0);
    else nudge_start(&S.nudge, k);
    return 1; }
  if (S.zone == 1) { /* Refresh + Addon chips */
    if (k == K_RIGHT) {
      if (S.chipIdx >= S.nchips - 1) { nudge_start(&S.nudge, k); return 1; }
      S.chipIdx++;
      if (S.chips[S.chipIdx] >= -1) { S.filter = S.chips[S.chipIdx]; S.idx = 0; S.enterAt = app_now(); rebuild(); }
    } else if (k == K_LEFT) {
      if (S.chipIdx > 0) { S.chipIdx--; if (S.chips[S.chipIdx] >= -1) { S.filter = S.chips[S.chipIdx]; S.idx = 0; S.enterAt = app_now(); rebuild(); } }
      else streams_close(0);
    } else if (k == K_OK) {
      if (S.chipIdx < S.nchips && S.chips[S.chipIdx] == -7) { sound_play(SND_TOGGLE); streams_reload_now(); }
      else if (S.bestPick) S.zone = 3;
      else if (S.n) S.zone = 0;
    } else if (k == K_DOWN) {
      if (S.bestPick) S.zone = 3;
      else if (S.total > 0) S.zone = 4;
      else if (S.n) S.zone = 0;
      else nudge_start(&S.nudge, k);
    } else if (k == K_UP) { if (is_ep_list()) { S.zone = 2; sound_focus(); } else nudge_start(&S.nudge, k); }
    else if (k == K_BACK) streams_close(0);
    return 1; }
  if (S.zone == 3) { /* Play best for this device CTA */
    if (k == K_OK) { if (S.bestPick) { sound_play(SND_TOGGLE); play_stream(S.bestPick); } }
    else if (k == K_UP) { S.zone = S.nchips > 1 ? 1 : (is_ep_list() ? 2 : 3); if (S.zone == 3) nudge_start(&S.nudge, k); }
    else if (k == K_DOWN) { if (S.total > 0) S.zone = 4; else if (S.n) S.zone = 0; else nudge_start(&S.nudge, k); }
    else if (k == K_LEFT || k == K_BACK) streams_close(0);
    else nudge_start(&S.nudge, k);
    return 1; }
  if (S.zone == 4) { /* Sort + multi-select filter toggle bar */
    if (k == K_RIGHT) { if (S.ctrlIdx < S.nqb) S.ctrlIdx++; else nudge_start(&S.nudge, k); }
    else if (k == K_LEFT) { if (S.ctrlIdx > 0) S.ctrlIdx--; else streams_close(0); }
    else if (k == K_OK) { if (S.ctrlIdx == 0) cycle_sort(); else if (S.ctrlIdx - 1 < S.nqb) toggle_qbit(S.qBtns[S.ctrlIdx - 1]); }
    else if (k == K_UP) { if (S.bestPick) S.zone = 3; else if (S.nchips > 1) S.zone = 1; else if (is_ep_list()) S.zone = 2; else nudge_start(&S.nudge, k); }
    else if (k == K_DOWN) { if (S.n) S.zone = 0; else nudge_start(&S.nudge, k); }
    else if (k == K_BACK) streams_close(0);
    return 1; }
  /* zone == 0: stream cards */
  if (k == K_DOWN) { if (S.idx < S.n - 1) S.idx++; else nudge_start(&S.nudge, k); }
  else if (k == K_UP) {
    if (S.idx > 0) S.idx--;
    else if (S.total > 0) S.zone = 4;
    else if (S.bestPick) S.zone = 3;
    else if (S.nchips > 1) S.zone = 1;
    else if (is_ep_list()) { S.zone = 2; sound_focus(); }
    else nudge_start(&S.nudge, k);
  }
  else if (k == K_RIGHT) { if (S.idx < S.n) info_open(); else nudge_start(&S.nudge, k); }
  else if (k == K_OK) { if (S.idx < S.n) { S.holding = 1; S.swelled = 0; S.holdAt = app_now(); } }
  else if (k == K_LEFT || k == K_BACK) streams_close(0);
  return 1;
}

static void row_name(int i, char *out, size_t cap) {
  const Stream *s = S.items[i];
  if (S.kind[i] == R_RESUME) { snprintf(out, cap, "%s", s->name); return; }
  size_t o = 0; out[0] = 0; const char *p = s->name;
  while (*p) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); while (l && (*p == ' ' || *p == '\t' || *p == '\r')) { p++; l--; } while (l && (p[l - 1] == ' ' || p[l - 1] == '\t' || p[l - 1] == '\r')) l--;
    if (l && o + 6 < cap) o += snprintf(out + o, cap - o, "%s%.*s", o ? "  \xc2\xb7  " : "", (int)l, p); if (!e) break; p = e + 1; }
  if (!out[0]) snprintf(out, cap, "%s", s->addon);
}
static const char *row_desc(int i) {
  const Stream *s = S.items[i];
  if (S.kind[i] == R_RESUME && S.resumeSum[0]) return S.resumeSum;
  if (!s->url[0] && s->ext[0]) { static char b[600]; snprintf(b, sizeof b, "%s%s%s", s->title, s->title[0] ? "\n" : "", T("Open on another device")); return b; }
  return s->title;
}

#define NM_PX 24
#define NM_LH 32.0f
#define DS_PX 22
#define DS_LH 31.0f
#define ICO 24.0f
static float head_h(void) { return 20 + text_line_height(21) + 8; }

static float badge_pill(float x, float y, float maxX, int rtl, const char *txt, uint32_t bg, uint32_t bd, uint32_t fg) {
  if (!txt || !*txt) return 0;
  float w = text_width(txt, 17, 800, 0.3f) + 18.0f, h = 28.0f;
  if (!rtl && x + w > maxX) return 0;
  if (rtl && x - w < maxX) return 0;
  float bx = rtl ? x - w : x;
  gfx_rrect(bx, y, w, h, 8.0f, bg);
  if (bd) gfx_ring(bx, y, w, h, 8.0f, 1.0f, bd);
  text_draw(txt, bx + w * 0.5f, y + (h - text_line_height(17)) * 0.5f, 17, 800, fg, 0.3f, 0, ALIGN_CENTER);
  return w + 7.0f;
}

static void layout(void) {
  if (S.laid) return; S.laid = 1; float y = 0; int lastG = -2;
  for (int i = 0; i < S.n; i++) {
    int g = S.itemGroup[i];
    S.headY[i] = -1;
    if (S.filter < 0 && S.sortMode == 0 && S.kind[i] == R_PLAIN && g != lastG) { S.headY[i] = y; y += head_h(); }
    if (S.kind[i] == R_PLAIN) lastG = g;
    char *nm = S.nm[i]; row_name(i, nm, sizeof S.nm[i]); const char *ds = row_desc(i); int ico = S.kind[i] != R_PLAIN;
    int sp = S.sp[i].hasAny;
    int nl = text_wrap_count(nm, LW - 44 - (ico ? ICO + 10 : 0), 2, NM_PX, 700, 0.1f);
    int dl = ds[0] ? text_wrap_count(ds, LW - 44, DS_MAX, DS_PX, 400, 0) : 0;
    S.itemY[i] = y;
    S.itemH[i] = 16 + (sp ? 38 : 0) + nl * NM_LH + (dl ? 6 + dl * DS_LH : 0) + 16;
    y += S.itemH[i] + 10;
  }
}

static void tick(float dt) {
  tween_tick(&S.x, dt > 0.034f ? 0.034f : dt); tween_tick(&S.op, dt > 0.034f ? 0.034f : dt); tween_tick(&S.out, dt);
  if (S.closing && !S.out.on && S.out.v <= 0) { S.closing = 0; sglass_free(&S.glass); sglass_free(&S.pglass); }
  nudge_tick(&S.nudge, dt); qt_tick(&S.chipsX, dt); qt_tick(&S.listY, dt); fpill_tick(&S.pill, dt); sglass_tick(&S.glass, dt);
  layout();
  /* Smart vertical scroll: keep previous row visible when possible, but never clip focused tall card off bottom */
  float viewH = SB_H - clip_y() - LIST_PAD - 16.0f;
  float y = 0;
  if (S.idx > 0 && S.idx < S.n) {
    y = S.itemY[S.idx - 1];
    float focBot = S.itemY[S.idx] + S.itemH[S.idx];
    if (focBot - y > viewH) y = focBot - viewH;
    if (y > S.itemY[S.idx]) y = S.itemY[S.idx];
    if (y < 0) y = 0;
  }
  qt_to(&S.listY, -y, 0.24f);
  if (S.zone == 0 && S.idx < S.n) fpill_to(&S.pill, 0, S.itemY[S.idx], LW, S.itemH[S.idx], GLIDE_DUR); else fpill_hide(&S.pill);
  fpill_tick(&S.chipPill, dt); qt_tick(&S.ulX, dt); qt_tick(&S.ulW, dt);
  tween_to(&S.phA, S.loading && !S.n ? 1 : 0, 0.22f, EASE_IN_OUT);
  tween_to(&S.msgA, !S.loading && !S.n ? 1 : 0, 0.26f, EASE_IN_OUT);
  tween_to(&S.spA, S.loading ? 1 : 0, 0.25f, EASE_IN_OUT);
  { char nl[96] = ""; if (S.loading && S.pend > 0) { char n[16]; snprintf(n, sizeof n, "%d", S.pend); snprintf(nl, sizeof nl, "%s", S.pend == 1 ? T("1 add-on left") : T1("{n} add-ons left", "n", n)); }
    if (nl[0] && strcmp(nl, S.left)) { snprintf(S.leftOld, sizeof S.leftOld, "%s", S.left); snprintf(S.left, sizeof S.left, "%s", nl); S.leftAt = app_now(); }
    tween_to(&S.leftA, S.loading && S.pend > 0 && app_now() - S.t > 1.2 ? 1 : 0, 0.3f, EASE_IN_OUT); tween_tick(&S.leftA, dt); }
  tween_tick(&S.phA, dt); tween_tick(&S.msgA, dt); tween_tick(&S.spA, dt); tween_tick(&S.infoK, dt); qt_tick(&S.infoY, dt); sglass_tick(&S.pglass, dt);
  { int rk = S.zone * 1000 + S.idx + (S.idx < S.n ? S.kind[S.idx] * 100000 : 0); if (rk != S.restKey) { S.restKey = rk; S.restAt = app_now(); } }
  if (S.info && S.infoHas && S.peekUrl[0] && !S.peekDone) {
    MkvPeek pk;
    if (mkv_peek_get(S.peekUrl, &pk) && pk.state != 0) {
      S.peek = pk; S.peekDone = 1;
      S.infoH = info_measure(&S.infoCopy, S.infoW);
      float ph = clampf(S.infoH + 2 * INFO_PAD, 180, SB_H - 2 * INFO_M);
      float py = clampf(S.infoTo[1] + S.infoTo[3] / 2 - ph / 2, INFO_M, SB_H - INFO_M - ph);
      S.infoTo[1] = py; S.infoTo[3] = ph;
      float mx = S.infoH - (ph - 2 * INFO_PAD); if (mx < 0) mx = 0;
      if (S.infoY.to > mx) qt_set(&S.infoY, mx);
      sglass_bake(&S.pglass, sheet_x() + PADX + S.infoTo[0], py, S.infoTo[2], ph);
    }
  }
  if (S.holding) {
    if (S.zone != 0 || S.idx >= S.n || !S.open) S.holding = 0;
    else if (app_hold_k(S.holdAt) >= 1) { S.holding = 0; info_open(); }
    else if (!app_ok_down()) { S.holding = 0; play(S.idx); }
    else if (app_hold_k(S.holdAt) > 0 && !S.swelled) { S.swelled = 1; sound_play(SND_HOLD); } }
}

static void chip_focus(int i, int b) { (void)b; if (S.zone != 1 || S.chipIdx != i) { S.zone = 1; S.chipIdx = i; } }
static void chip_act(int i, int b) { (void)b;
  if (S.chips[i] == -7) { S.zone = 1; S.chipIdx = i; sound_play(SND_TOGGLE); streams_reload_now(); return; }
  if (S.filter != S.chips[i]) { S.zone = 1; S.chipIdx = i; S.filter = S.chips[i]; S.idx = 0; S.enterAt = app_now(); rebuild(); } }
static void best_focus(int a, int b) { (void)a; (void)b; S.zone = 3; }
static void best_act(int a, int b) { (void)a; (void)b; S.zone = 3; if (S.bestPick) { sound_play(SND_TOGGLE); play_stream(S.bestPick); } }
static void ctrl_focus(int i, int b) { (void)b; S.zone = 4; S.ctrlIdx = i; }
static void ctrl_act(int i, int b) { (void)b; S.zone = 4; S.ctrlIdx = i; if (i == 0) cycle_sort(); else if (i - 1 >= 0 && i - 1 < S.nqb) toggle_qbit(S.qBtns[i - 1]); }
static void item_focus(int i, int b) { (void)b; if (S.zone != 0 || S.idx != i) { S.zone = 0; S.idx = i; } }
static void item_act(int i, int b) { (void)b; S.zone = 0; S.idx = i; play(i); }
static void outside_act(int a, int b) { (void)a; (void)b; streams_close(0); }
static void spinner(float cx, float cy) { ui_spinner(cx, cy, 10); }

static void chip_text(int i, char *lbl, size_t lc, char *cnt, size_t cc) {
  int g = S.chips[i]; cnt[0] = 0;
  if (g == -7) { lbl[0] = 0; }
  else if (g == -1) { snprintf(lbl, lc, "%s", T("All")); snprintf(cnt, cc, "%d", count()); }
  else { snprintf(lbl, lc, "%s", S.groups[g].name); snprintf(cnt, cc, "%d", S.groups[g].n); }
}

static void draw_chip_row(float x0, float y, int rtl) {
  float x = 0; float xs[MAXCHIPS], *ws = S.chW;
  if (!S.chipsLaid || S.chLg != i18n_gen()) {
    S.chipsLaid = 1; S.chLg = i18n_gen();
    for (int i = 0; i < S.nchips; i++) {
      chip_text(i, S.chLbl[i], sizeof S.chLbl[i], S.chCnt[i], sizeof S.chCnt[i]);
      if (S.chips[i] == -7) ws[i] = 52.0f;
      else ws[i] = 38.0f + text_width(S.chLbl[i], 22, 600, 0) + (S.chCnt[i][0] ? 9.0f + text_width(S.chCnt[i], 20, 600, 0) : 0);
    }
  }
  for (int i = 0; i < S.nchips; i++) { xs[i] = x; x += ws[i] + 10.0f; }
  int cu = -1; for (int i = 0; i < S.nchips; i++) if (S.chips[i] == S.filter) cu = i;
  int track = (S.zone == 1 && S.chipIdx < S.nchips) ? S.chipIdx : (cu >= 0 ? cu : 0);
  float want = 0;
  if (track < S.nchips) { float e = xs[track] + ws[track]; if (e > LW - 20) want = e - LW + 20; }
  qt_to(&S.chipsX, want, 0.24f);
  gfx_clip_push(x0 - 6, y - 6, LW + 12, 68);
  if (S.zone == 1 && S.chipIdx < S.nchips) fpill_to(&S.chipPill, xs[S.chipIdx], 0, ws[S.chipIdx], 50, GLIDE_DUR); else fpill_hide(&S.chipPill);
  #define CHIP_X(lx_, w_) (rtl ? x0 + LW - ((lx_) - S.chipsX.v) - (w_) : x0 + (lx_) - S.chipsX.v)
  { float nx = S.zone == 1 ? nudge_x(&S.nudge) : 0;
    if (S.chipPill.a.v > 0.001f) { gfx_offset_push(CHIP_X(S.chipPill.x.v, S.chipPill.w.v) - S.chipPill.x.v + nx, y); fpill_draw(&S.chipPill, 25, 0.96f); gfx_offset_pop(); } }
  for (int i = 0; i < S.nchips; i++) {
    const char *lbl = S.chLbl[i], *cnt = S.chCnt[i];
    int cur = S.chips[i] == S.filter, f = S.zone == 1 && i == S.chipIdx;
    float cx = CHIP_X(xs[i], ws[i]), h = 50.0f;
    float nx = f ? nudge_x(&S.nudge) : 0; cx += nx;
    if (!f) {
      gfx_rrect(cx, y, ws[i], h, 25, cur ? acc_a(0.32f) : RGBA(20, 21, 28, 200));
      gfx_ring(cx, y, ws[i], h, 25, 1.1f, cur ? acc_a(0.85f) : WHITE_A(36));
    }
    hit_add(cx, y, ws[i], h, chip_focus, chip_act, i, 0);
    uint32_t fg = f ? ACC_FG : cur ? WHITE_A(255) : WHITE_A(205);
    if (S.chips[i] == -7) {
      icon_draw("restart", cx + (ws[i] - 24) * 0.5f, y + (h - 24) * 0.5f, 24, fg);
    } else {
      float ty = y + (h - text_line_height(22)) * 0.5f;
      if (!cnt[0]) text_draw(lbl, cx + ws[i] * 0.5f, ty, 22, 600, fg, 0, 0, ALIGN_CENTER);
      else if (rtl) { text_draw(cnt, cx + 19, y + (h - text_line_height(20)) * 0.5f, 20, 600, col_alpha(fg, 0.68f), 0, 0, ALIGN_LEFT); text_draw(lbl, cx + ws[i] - 19, ty, 22, 600, fg, 0, 0, ALIGN_RIGHT); }
      else { float w = text_draw(lbl, cx + 19, ty, 22, 600, fg, 0, 0, ALIGN_LEFT); text_draw(cnt, cx + 19 + w + 9, y + (h - text_line_height(20)) * 0.5f, 20, 600, col_alpha(fg, 0.68f), 0, 0, ALIGN_LEFT); }
    }
  }
  gfx_clip_pop();
  #undef CHIP_X
}

static float row_in(int i, int vis, double now, float *dy) {
  float e = (float)((now - S.enterAt - 0.025 * (vis < 8 ? vis : 8)) / 0.24); e = e < 0 ? 0 : e > 1 ? 1 : e; e = 1 - (1 - e) * (1 - e) * (1 - e);
  float f = S.nwAt[i] > 0 && now - S.nwAt[i] < 0.3 ? (float)((now - S.nwAt[i]) / 0.3) : 1; f = 1 - (1 - f) * (1 - f) * (1 - f);
  float out = S.closing ? 1 - S.out.v : 0;
  *dy = (1 - e) * 14 + (1 - f) * 10 + out * 8; return e * f;
}

static void draw_info(float x0, int rtl) {
  if (!S.infoHas) return;
  const Stream *s = &S.infoCopy; float k = S.infoK.v, e = clampf(k, 0, 1);
  float px = x0 + lerpf(S.infoFrom[0], S.infoTo[0], e), py = lerpf(S.infoFrom[1], S.infoTo[1], e), pw = lerpf(S.infoFrom[2], S.infoTo[2], e), ph = lerpf(S.infoFrom[3], S.infoTo[3], e);
  hit_shield(px, py, pw, ph);
  gfx_shadow(px, py + 14, pw, ph, 20, 46, BLACK_A((int)(120 * e)));
  sglass_draw(&S.pglass, px, py, pw, ph, 20);
  if (e < 1) gfx_rrect(px, py, pw, ph, 20, col_alpha(ACC, 1 - e));
  gfx_ring(px, py, pw, ph, 20, 1, WHITE_A((int)(34 * e)));
  float ca = clampf((k - 0.55f) / 0.45f, 0, 1); if (ca <= 0.001f) return;
  int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT; float w = S.infoW, tx = rtl ? px + pw - INFO_PAD : px + INFO_PAD;
  gfx_clip_push(px + 4, py + 4, pw - 8, ph - 8); gfx_opacity_push(ca); gfx_offset_push(0, (1 - ca) * 8 - S.infoY.v);
  float y = py + INFO_PAD; char sub[320]; info_sub(s, sub, sizeof sub);
  text_draw(info_title(), tx, y, 30, 700, WHITE_A(255), -0.2f, w, al); y += text_line_height(30) + 8;
  y += text_draw_wrapped(sub, tx, y + (32 - text_line_height(24)) / 2, w, 3, 24, 600, ACC3, 0, al, 32) * 32.0f;
  if (S.peekUrl[0]) {
    if (!S.peekDone) {
      y += 24; char lb[64]; snprintf(lb, sizeof lb, "%s", T("File tracks")); text_upper(lb, sizeof lb);
      text_draw(lb, tx, y, 21, 800, RGB(0x6c, 0xf5, 0xc2), 1.4f, w, al); y += text_line_height(21) + 6;
      text_draw(T("Inspecting file tracks…"), tx, y + (34 - text_line_height(24)) / 2, 24, 500, WHITE_A(185), 0, w, al); y += 34.0f;
    } else if (S.peek.state == 1) {
      char pt[512]; peek_format(&S.peek, pt, sizeof pt);
      if (pt[0]) {
        y += 24; char lb[64]; snprintf(lb, sizeof lb, "%s", T("File tracks")); text_upper(lb, sizeof lb);
        text_draw(lb, tx, y, 21, 800, RGB(0x6c, 0xf5, 0xc2), 1.4f, w, al); y += text_line_height(21) + 6;
        y += text_draw_wrapped(pt, tx, y + (34 - text_line_height(24)) / 2, w, 12, 24, 600, WHITE_A(245), 0, al, 34) * 34.0f;
      }
    }
  }
  for (int i = 0; i < 3; i++) { const char *t = info_text(s, i); if (!t[0]) continue; y += 26;
    char lb[64]; snprintf(lb, sizeof lb, "%s", T(INFO_LBL[i])); text_upper(lb, sizeof lb);
    text_draw(lb, tx, y, 21, 800, WHITE_A(166), 1.4f, w, al); y += text_line_height(21) + 6;
    y += text_draw_wrapped(t, tx, y + (36 - text_line_height(26)) / 2, w, 80, 26, 400, WHITE_A(230), 0, al, 36) * 36.0f; }
  gfx_offset_pop(); gfx_opacity_pop(); gfx_clip_pop();
  float mx = S.infoH - (S.infoTo[3] - 2 * INFO_PAD);
  if (mx > 1 && S.infoY.v < mx - 1) { gfx_opacity_push(ca); gfx_clip_push(px, py + ph - 56, pw, 56); gfx_rrect_v(px, py + ph - 76, pw, 76, 20, BLACK_A(0), BLACK_A(90)); gfx_clip_pop(); gfx_opacity_pop(); }
}

static void draw(void) {
  float a = S.closing ? S.out.v : S.open ? S.op.v : 0; if (a <= 0.001f) return;
  layout();
  int rtl = app_rtl(); float sx = sheet_x(), dx = S.x.v * (rtl ? -1 : 1);
  gfx_opacity_push(a); gfx_offset_push(dx, 0);
  if (S.open) { hit_act(0, 0, SB_W, SB_H, outside_act, 0, 0); hit_shield(sx, 0, SW, SB_H); }
  float bx = rtl ? sx - 40 : sx, bw = SW + 40;
  if (S.glass.ok && S.glass.a.v >= 0.999f) gfx_shadow_under(rtl ? bx + 24 : bx - 24, 0, bw, SB_H, 32, 70, BLACK_A(135), bx, 0, bw, SB_H, 32); else gfx_shadow(rtl ? bx + 24 : bx - 24, 0, bw, SB_H, 32, 70, BLACK_A(135));
  sglass_draw(&S.glass, bx, 0, bw, SB_H, 32);
  if (S.open && !S.closing && a >= 0.999f && fabsf(dx) < 0.01f && S.glass.ok && S.glass.a.v >= 0.999f) app_occluder(bx + 24, 0, bw - 48, SB_H);
  gfx_clip_push(rtl ? sx + SW - 1 : sx, 1, 1, SB_H - 2); gfx_ring(bx, 0, bw, SB_H, 32, 1, WHITE_A(26)); gfx_clip_pop();

  float x0 = sx + PADX, lx = rtl ? x0 + LW : x0; int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  /* ---- Header (Editorial: Eyebrow S1 E1 or Streams -> Bold Title -> Show Subtitle + clamped Watched pill) ---- */
  float y = 38.0f;
  const char *eyeTxt = S.epEyebrow[0] ? S.epEyebrow : T("Streams");
  uint32_t eyeCol = S.epEyebrow[0] ? (ACC2 | 0xff000000u) : WHITE_A(184);
  float hw = text_draw(eyeTxt, lx, y + (28 - text_line_height(22)) / 2, 22, 700, eyeCol, 0.3f, LW - 240, al);
  if (S.spA.v > 0.001f) { gfx_opacity_push(S.spA.v); spinner(rtl ? lx - hw - 14 - 10 : lx + hw + 14 + 10, y + 14); gfx_opacity_pop(); }
  if (S.leftA.v > 0.001f && S.left[0]) {
    float tx = rtl ? lx - hw - 14 - 20 - 12 : lx + hw + 14 + 20 + 12, ty = y + 14 - text_line_height(19) / 2.0f;
    float ke = (float)((app_now() - S.leftAt) / 0.28); if (ke > 1) ke = 1; ke = ease_apply(EASE_CSS_EASE, ke);
    gfx_opacity_push(S.leftA.v);
    if (ke < 1 && S.leftOld[0]) { gfx_opacity_push(1 - ke); text_draw(S.leftOld, tx, ty - 6 * ke, 19, 500, WHITE_A(160), 0.1f, 0, al); gfx_opacity_pop(); }
    gfx_opacity_push(ke); text_draw(S.left, tx, ty + 6 * (1 - ke), 19, 500, WHITE_A(160), 0.1f, 0, al); gfx_opacity_pop();
    gfx_opacity_pop();
  }
  y += 32.0f;
  const char *headMain = S.epTitle[0] ? S.epTitle : S.title;
  const char *headSub = S.epTitle[0] ? S.title : S.ep;
  text_draw(headMain, lx, y + (42 - text_line_height(34)) / 2, 34, 700, WHITE_A(255), -0.4f, LW, al);
  y += 44.0f;
  if (headSub[0] || is_ep_list()) {
    float wPillW = 0;
    if (is_ep_list()) {
      Item it = ep_item(); int on = lib_is_marked_watched(&it), f = S.zone == 2; const char *lb = T(on ? "Watched" : "Mark as watched");
      float h = 38.0f, w = 34 + 8 + text_width(lb, 19, 600, 0) + 18;
      if (w > 280.0f) w = 280.0f;
      wPillW = w + 16.0f;
      float px = rtl ? x0 : x0 + LW - w, py = y + (text_line_height(22) - h) * 0.5f, nx = f ? nudge_x(&S.nudge) : 0;
      hit_add(px, py, w, h, NULL, ep_act, 0, 0);
      gfx_offset_push(nx, 0);
      if (f) gfx_rrect(px, py, w, h, h * 0.5f, ACC | 0xff000000u);
      else { gfx_rrect(px, py, w, h, h * 0.5f, on ? acc_a(0.36f) : WHITE_A(20)); gfx_ring(px, py, w, h, h * 0.5f, 1, WHITE_A(44)); }
      uint32_t fg = f ? ACC_FG : WHITE_A(240);
      icon_draw(on ? "check" : "eye", rtl ? px + w - 12 - 22 : px + 12, py + (h - 22) * 0.5f, 22, fg);
      text_draw(lb, rtl ? px + w - 42 : px + 42, py + (h - text_line_height(19)) * 0.5f, 19, 600, fg, 0, w - 54, al);
      gfx_offset_pop();
    }
    if (headSub[0]) text_draw(headSub, lx, y, 22, 500, DS_TEXT_2, 0, LW - wPillW, al);
  }

  /* ---- Row 1: Refresh + Addon Filter Pills ---- */
  if (S.nchips > 1) draw_chip_row(x0, CHIPS_Y, rtl);

  /* ---- Row 2: Full-width Accent "Play best for this device" CTA ---- */
  if (S.bestPick) {
    float by = S.nchips > 1 ? BEST_Y : CHIPS_Y;
    int fb = S.zone == 3;
    float nx = fb ? nudge_x(&S.nudge) : 0, ny = fb ? nudge_y(&S.nudge) : 0;
    hit_add(x0, by, LW, BEST_H, best_focus, best_act, 0, 0);
    gfx_offset_push(nx, ny);
    uint32_t cTop = fb ? col_mix(ACC | 0xff000000u, 0xffffffffu, 0.14f) : (ACC | 0xff000000u);
    uint32_t cBot = fb ? (ACC | 0xff000000u) : col_mix(ACC | 0xff000000u, 0xff000000u, 0.18f);
    gfx_shadow(x0, by + 10, LW, BEST_H, 18, 28, col_alpha(ACC, fb ? 0.55f : 0.32f));
    gfx_rrect_v(x0, by, LW, BEST_H, 18, cTop, cBot);
    gfx_ring(x0, by, LW, BEST_H, 18, fb ? 2.2f : 1.1f, fb ? WHITE_A(230) : WHITE_A(75));
    float cx0 = rtl ? x0 + LW - 44 : x0 + 44, cy0 = by + BEST_H * 0.5f;
    gfx_circle(cx0, cy0, 22, col_alpha(ACC_FG, 0.18f));
    icon_draw("play", cx0 - 11, cy0 - 11, 22, ACC_FG);
    float tx0 = rtl ? x0 + LW - 82 : x0 + 82, tw = LW - 106;
    text_draw(T("Play best for this device"), tx0, by + 13, 24, 700, ACC_FG, -0.2f, tw, al);
    if (S.bestSum[0]) text_draw(S.bestSum, tx0, by + 44, 18, 600, col_alpha(ACC_FG, 0.84f), 0.1f, tw, al);
    gfx_offset_pop();
  }

  /* ---- Row 3: Sort Button + Combinable Multi-Select Filter Toggles + Stream Count Line ---- */
  if (S.total > 0) {
    float cy = ctrl_y();
    const char *sortLbl = S.sortMode == 1 ? T("Best quality") : S.sortMode == 2 ? T("Smallest") : T("Addon order");
    float sw = text_width(sortLbl, 19, 700, 0) + 56.0f;
    if (sw < 170.0f) sw = 170.0f;
    if (S.nqb == 0) sw = LW;
    float cx = rtl ? x0 + LW - sw : x0;
    {
      int f = S.zone == 4 && S.ctrlIdx == 0, act = S.sortMode != 0;
      float nx = f ? nudge_x(&S.nudge) : 0, ny = f ? nudge_y(&S.nudge) : 0;
      hit_add(cx, cy, sw, CTRL_H, ctrl_focus, ctrl_act, 0, 0);
      gfx_offset_push(nx, ny);
      gfx_rrect(cx, cy, sw, CTRL_H, 14, f ? (ACC | 0xff000000u) : act ? acc_a(0.24f) : RGBA(20, 21, 28, 210));
      gfx_ring(cx, cy, sw, CTRL_H, 14, f ? 1.8f : 1.1f, f ? WHITE_A(220) : act ? acc_a(0.75f) : WHITE_A(36));
      uint32_t fg = f ? ACC_FG : act ? WHITE_A(250) : WHITE_A(218);
      icon_draw("lib_sort", cx + 16, cy + (CTRL_H - 20) * 0.5f, 20, fg);
      text_draw(sortLbl, cx + 44, cy + (CTRL_H - text_line_height(19)) * 0.5f, 19, 700, fg, 0, sw - 54, ALIGN_LEFT);
      gfx_offset_pop();
    }
    float fx = rtl ? cx - 10.0f : cx + sw + 10.0f;
    for (int qi = 0; qi < S.nqb; qi++) {
      char ql[32]; qbit_label(S.qBtns[qi], ql, sizeof ql);
      int on = (S.qMask & S.qBtns[qi]) != 0;
      int f = S.zone == 4 && S.ctrlIdx == qi + 1;
      float qw = text_width(ql, 19, 700, 0) + (on ? 46.0f : 32.0f);
      float qx = rtl ? fx - qw : fx;
      if ((!rtl && qx + qw > x0 + LW + 2) || (rtl && qx < x0 - 2)) break;
      float nx = f ? nudge_x(&S.nudge) : 0, ny = f ? nudge_y(&S.nudge) : 0;
      hit_add(qx, cy, qw, CTRL_H, ctrl_focus, ctrl_act, qi + 1, 0);
      gfx_offset_push(nx, ny);
      gfx_rrect(qx, cy, qw, CTRL_H, 14, f ? (ACC | 0xff000000u) : on ? acc_a(0.28f) : RGBA(20, 21, 28, 205));
      gfx_ring(qx, cy, qw, CTRL_H, 14, f ? 1.8f : 1.1f, f ? WHITE_A(230) : on ? acc_a(0.85f) : WHITE_A(36));
      uint32_t fg = f ? ACC_FG : on ? WHITE_A(255) : WHITE_A(212);
      if (on) {
        icon_draw("check", qx + 12, cy + (CTRL_H - 18) * 0.5f, 18, fg);
        text_draw(ql, qx + 34, cy + (CTRL_H - text_line_height(19)) * 0.5f, 19, 700, fg, 0, 0, ALIGN_LEFT);
      } else {
        text_draw(ql, qx + qw * 0.5f, cy + (CTRL_H - text_line_height(19)) * 0.5f, 19, 700, fg, 0, 0, ALIGN_CENTER);
      }
      gfx_offset_pop();
      fx = rtl ? qx - 8.0f : qx + qw + 8.0f;
    }
    /* Stream count summary: "44 OF 44 STREAMS · BY ADDON" */
    char cntLine[128], n1[12], n2[12];
    int plainShown = 0; for (int i = 0; i < S.n; i++) if (S.kind[i] == R_PLAIN) plainShown++;
    snprintf(n1, sizeof n1, "%d", plainShown); snprintf(n2, sizeof n2, "%d", S.total);
    const char *modeTxt = S.sortMode == 1 ? T("By quality") : S.sortMode == 2 ? T("By size") : T("By addon");
    snprintf(cntLine, sizeof cntLine, "%s \xc2\xb7 %s", T2("{a} of {b} streams", "a", n1, "b", n2), modeTxt);
    text_upper(cntLine, sizeof cntLine);
    text_draw(cntLine, lx, cy + CTRL_H + 10, 15, 700, DS_TEXT_3, 0.8f, LW, al);
  }

  /* ---- Stream List ---- */
  float clY = clip_y();
  gfx_clip_push(x0 - 16, clY, LW + 32, SB_H - clY);
  gfx_offset_push(0, clY + LIST_PAD + S.listY.v);
  if (S.msgA.v > 0.001f && !S.n) {
    const char *m = S.qMask != 0 ? T("No streams match this filter.") : S.filter >= 0 ? T("No streams from this provider yet…") : emptyNote[0] ? emptyNote : T("No streams found.");
    text_draw(m, rtl ? lx - 22 : lx + 22, 28 + 8 * (1 - S.msgA.v), 24, 400, WHITE_A((int)(205 * S.msgA.v)), 0, LW - 44, al);
  }
  if (S.phA.v > 0.001f) {
    gfx_opacity_push(S.phA.v);
    float yy = 0, rh = 16 + 38 + NM_LH + 6 + 2 * DS_LH + 16;
    static const float NW[4] = { 0.36f, 0.5f, 0.42f, 0.3f }, DW[4] = { 0.78f, 0.64f, 0.72f, 0.7f };
    ph_text(rtl ? lx - 22 : lx + 22, yy + 20, 170, 1, 21, text_line_height(21), al); yy += head_h();
    for (int i = 0; i < 4 && yy < SB_H - clY; i++) {
      gfx_opacity_push(1 - 0.22f * i);
      gfx_rrect(x0, yy, LW, rh, 18, WHITE_A(14));
      float tx = rtl ? lx - 22 : x0 + 22;
      ph_text(tx, yy + 16, (LW - 44) * NW[i], 1, NM_PX, NM_LH, al);
      ph_text(tx, yy + 16 + NM_LH + 10, (LW - 44) * DW[i], 2, DS_PX, DS_LH, al);
      gfx_opacity_pop(); yy += rh + 10;
    }
    gfx_opacity_pop();
  }

  float top = -S.listY.v - 10, bot = -S.listY.v + SB_H - clY; double now = app_now();
  int vis0 = -1; for (int i = 0; i < S.n; i++) if (S.itemY[i] + S.itemH[i] >= top) { vis0 = i; break; }
  for (int i = 0; i < S.n; i++) {
    float iy = S.itemY[i], ih = S.itemH[i]; if (iy > bot) break; if (iy + ih < top) continue;
    float rdy, fa = row_in(i, i - vis0, now, &rdy);
    int isPref = S.sp[i].isPref && S.kind[i] == R_PLAIN;
    int isSpec = S.kind[i] != R_PLAIN;
    if (isSpec) {
      gfx_rrect(x0, iy + rdy, LW, ih, 18, acc_a(0.18f * fa));
      gfx_ring(x0, iy + rdy, LW, ih, 18, 1.2f, acc_a(0.55f * fa));
      gfx_rrect(rtl ? x0 + LW - 5 : x0, iy + rdy + 14, 5, ih - 28, 2.5f, acc_a(0.95f * fa));
    } else if (isPref) {
      gfx_rrect(x0, iy + rdy, LW, ih, 18, RGBA(20, 42, 34, (int)(200 * fa + .5f)));
      gfx_ring(x0, iy + rdy, LW, ih, 18, 1.2f, RGBA(44, 214, 154, (int)(120 * fa + .5f)));
      gfx_rrect(rtl ? x0 + LW - 5 : x0, iy + rdy + 14, 5, ih - 28, 2.5f, RGBA(52, 224, 162, (int)(225 * fa + .5f)));
    } else {
      gfx_rrect(x0, iy + rdy, LW, ih, 18, RGBA(18, 19, 25, (int)(210 * fa + .5f)));
      gfx_ring(x0, iy + rdy, LW, ih, 18, 1.0f, WHITE_A((int)(30 * fa + .5f)));
    }
  }
  if (S.zone == 0 && S.n) {
    float pdy, pa = row_in(S.idx, S.idx - vis0, now, &pdy);
    gfx_opacity_push(pa * (1 - S.infoK.v));
    gfx_offset_push(x0 + nudge_x(&S.nudge), nudge_y(&S.nudge) + pdy);
    fpill_draw(&S.pill, 18, 0.97f);
    gfx_offset_pop(); gfx_opacity_pop();
  }

  for (int i = 0; i < S.n; i++) {
    float iy = S.itemY[i], ih = S.itemH[i]; if (iy > bot) break;
    if (iy + ih < top && (S.headY[i] < 0 || S.headY[i] + head_h() < top)) continue;
    int g = S.itemGroup[i]; float rdy, fa = row_in(i, i - vis0, now, &rdy);
    if (fa < 1) gfx_opacity_push(fa); if (rdy > 0.01f) gfx_offset_push(0, rdy);
    if (S.headY[i] >= 0) text_draw(S.groups[g].name, rtl ? lx - 14 : lx + 14, S.headY[i] + 20, 21, 700, WHITE_A(218), 0, LW - 28, al);
    int f = S.zone == 0 && i == S.idx; float nx = f ? nudge_x(&S.nudge) : 0, ny = f ? nudge_y(&S.nudge) : 0;
    hit_add(x0, iy, LW, ih, item_focus, item_act, i, 0);
    const char *nm = S.nm[i]; const char *ds = row_desc(i); int ico = S.kind[i] != R_PLAIN;
    const RowSpec *sp = &S.sp[i];
    float tx = rtl ? lx - 22 + nx : x0 + 22 + nx, ty = iy + 16 + ny; uint32_t nc = f ? ACC_FG : ACC3;

    /* ---- Top Tech-Badge Strip (Service, 4K UHD, DV, HDR10, HEVC, Audio, Lang, Source, Size) ---- */
    if (sp->hasAny) {
      float szW = sp->size[0] ? text_width(sp->size, 19, 800, 0) + 16 : 0;
      float px = rtl ? x0 + LW - 22 + nx : x0 + 22 + nx;
      float limX = rtl ? x0 + 22 + nx + szW : x0 + LW - 22 + nx - szW;
      uint32_t fBg = col_alpha(ACC_FG, 0.16f), fBd = col_alpha(ACC_FG, 0.42f);
      float step;
      #define ADD_BDG(txt_, bg_, bd_, fg_) do { step = badge_pill(px, ty, limX, rtl, (txt_), (bg_), (bd_), (fg_)); px += rtl ? -step : step; } while (0)
      if (sp->service[0]) {
        int isUnc = !strcmp(sp->service, "Uncached");
        if (sp->cached) ADD_BDG(sp->service, f ? fBg : RGBA(24, 168, 124, 48), f ? fBd : RGBA(52, 211, 153, 150), f ? ACC_FG : RGB(0x6e, 0xe7, 0xb7));
        else if (isUnc) ADD_BDG(T("Uncached"), f ? fBg : RGBA(217, 119, 6, 44), f ? fBd : RGBA(251, 191, 36, 145), f ? ACC_FG : RGB(0xfb, 0xbf, 0x24));
        else ADD_BDG(sp->service, f ? fBg : acc_a(0.28f), f ? fBd : acc_a(0.60f), f ? ACC_FG : ACC3);
      }
      if (sp->res[0]) {
        int is4k = sp->resN >= 2160, isFhd = sp->resN == 1080 || sp->resN == 1440;
        uint32_t bg = f ? fBg : is4k ? RGBA(245, 185, 55, 52) : isFhd ? RGBA(59, 130, 246, 46) : WHITE_A(20);
        uint32_t bd = f ? fBd : is4k ? RGBA(255, 210, 96, 165) : isFhd ? RGBA(96, 165, 250, 145) : WHITE_A(46);
        uint32_t fg = f ? ACC_FG : is4k ? RGB(0xff, 0xd6, 0x66) : isFhd ? RGB(0x93, 0xc5, 0xfd) : WHITE_A(225);
        ADD_BDG(sp->res, bg, bd, fg);
      }
      if (sp->dv) ADD_BDG("Dolby Vision", f ? fBg : RGBA(168, 85, 247, 46), f ? fBd : RGBA(216, 180, 254, 150), f ? ACC_FG : RGB(0xe9, 0xd5, 0xff));
      if (sp->hdr[0]) ADD_BDG(sp->hdr, f ? fBg : RGBA(234, 179, 8, 38), f ? fBd : RGBA(250, 204, 21, 130), f ? ACC_FG : RGB(0xfd, 0xe0, 0x47));
      if (sp->vcodec[0]) {
        int isHevc = !strcmp(sp->vcodec, "HEVC"), isAv1 = !strcmp(sp->vcodec, "AV1");
        ADD_BDG(sp->vcodec, f ? fBg : isHevc ? RGBA(16, 185, 129, 36) : isAv1 ? RGBA(14, 165, 233, 38) : WHITE_A(18),
                f ? fBd : isHevc ? RGBA(52, 211, 153, 125) : isAv1 ? RGBA(56, 189, 248, 125) : WHITE_A(44),
                f ? ACC_FG : isHevc ? RGB(0x6e, 0xe7, 0xb7) : isAv1 ? RGB(0x7d, 0xd3, 0xfc) : WHITE_A(220));
      }
      if (sp->audio[0]) ADD_BDG(sp->audio, f ? fBg : RGBA(6, 182, 212, 38), f ? fBd : RGBA(103, 232, 249, 130), f ? ACC_FG : RGB(0xa5, 0xf3, 0xfc));
      if (sp->lang[0]) ADD_BDG(sp->lang, f ? fBg : sp->isPref ? RGBA(16, 185, 129, 64) : WHITE_A(20), f ? fBd : sp->isPref ? RGBA(52, 211, 153, 180) : WHITE_A(48), f ? ACC_FG : sp->isPref ? RGB(0x6c, 0xf5, 0xc2) : WHITE_A(225));
      if (sp->source[0]) {
        int isRm = !strcmp(sp->source, "REMUX");
        ADD_BDG(sp->source, f ? fBg : isRm ? RGBA(20, 184, 166, 46) : WHITE_A(16), f ? fBd : isRm ? RGBA(94, 234, 212, 145) : WHITE_A(42), f ? ACC_FG : isRm ? RGB(0x5e, 0xea, 0xd4) : WHITE_A(212));
      }
      if (sp->sameRel) ADD_BDG(T("Same release"), f ? fBg : RGBA(56, 189, 248, 48), f ? fBd : RGBA(125, 211, 252, 160), f ? ACC_FG : RGB(0x7d, 0xd3, 0xfc));
      if (sp->mirrors > 0) {
        char mb[32], mn[12]; snprintf(mn, sizeof mn, "%d", sp->mirrors);
        snprintf(mb, sizeof mb, "%s", sp->mirrors == 1 ? T("+1 mirror") : T1("+{n} mirrors", "n", mn));
        ADD_BDG(mb, f ? fBg : RGBA(148, 163, 184, 34), f ? fBd : RGBA(148, 163, 184, 120), f ? ACC_FG : RGB(0xcb, 0xd5, 0xe1));
      }
      #undef ADD_BDG
      if (sp->size[0]) text_draw(sp->size, rtl ? x0 + 22 + nx : x0 + LW - 22 + nx, ty + (28 - text_line_height(19)) * 0.5f, 19, 800, f ? ACC_FG : WHITE_A(240), 0, szW, rtl ? ALIGN_LEFT : ALIGN_RIGHT);
      ty += 38.0f;
    }

    if (ico) { icon_draw("play", rtl ? tx - ICO : tx, ty + (NM_LH - ICO) * 0.5f + 1, ICO, nc); tx += rtl ? -(ICO + 10) : ICO + 10; }
    int nl = text_draw_wrapped(nm, tx, ty + (NM_LH - text_line_height(NM_PX)) * 0.5f, LW - 44 - (ico ? ICO + 10 : 0), 2, NM_PX, 700, f ? ACC_FG : (ico ? ACC3 : WHITE_A(248)), 0.1f, al, NM_LH);
    ty += nl * NM_LH + 6.0f;
    if (ds[0]) text_draw_wrapped(ds, rtl ? lx - 22 + nx : x0 + 22 + nx, ty + (DS_LH - text_line_height(DS_PX)) * 0.5f, LW - 44, DS_MAX, DS_PX, 400, f ? ACC_FG : WHITE_A(205), 0, al, DS_LH);
    if (f) {
      float ha = (float)((now - S.restAt - 3) / 0.4); ha = ha < 0 ? 0 : ha > 1 ? 1 : ha;
      if (S.holding || S.info) ha = 0;
      if (ha > 0) {
        const char *ht = T("Hold for details");
        float hw2 = 42.0f + text_width(ht, 19, 600, 0) + 18.0f, hh2 = 34.0f;
        float hbx = rtl ? x0 + 14 + nx : x0 + LW - 14 - hw2 + nx, hby = iy + ih - 40 + ny;
        gfx_rrect(hbx, hby, hw2, hh2, 17.0f, RGBA(10, 11, 16, (int)(185 * ha + 0.5f)));
        gfx_ring(hbx, hby, hw2, hh2, 17.0f, 1.0f, WHITE_A((int)(46 * ha + 0.5f)));
        key_hint(rtl ? hbx + 12 : hbx + hw2 - 12, hby + hh2 * 0.5f, K_OK, ht, WHITE_A((int)(236 * ha + 0.5f)), !rtl);
      }
      float hk = S.holding ? app_hold_k(S.holdAt) : 0; if (hk > 0) hold_trace_draw(x0 + nx, iy + ny, LW, ih, 18, ease_apply(EASE_IN_OUT, hk));
    }
    if (rdy > 0.01f) gfx_offset_pop(); if (fa < 1) gfx_opacity_pop();
  }
  gfx_offset_pop(); gfx_clip_pop();
  if (S.infoK.v > 0.001f && S.infoHas) draw_info(x0, rtl);
  gfx_offset_pop(); gfx_opacity_pop();
}
