/* Classic Home layout module — Apple TV+ / Infuse full-bleed hero:
 * luminous photography, balanced left scrim, crisp Regular (400) body, cohesive 10-foot TV scale. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "core/store.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CL_HERO_Y 116.0f
#define CL_META_PX 24

void home_classic_hero(const HomeHostOps *ops, const HomeHeroData *h, float yOffset) {
  const LayoutTokens *tok = home_tokens(LY_CLASSIC);
  int rtl = app_rtl(), align = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float x = rtl ? SB_W - tok->heroPadX : tok->heroPadX;
  float y = CL_HERO_Y;
  float nameW = tok->heroMaxW;
  int namePx = 66, nameN = 2;
  float lw, lh; GLuint lt;

  gfx_opacity_push(h->alpha);
  gfx_offset_push(0, yOffset);

  if (!strcmp(h->id, LIVE_ALL_ID)) {
    int tot = 0, nc = live_catalogs();
    for (int c = 0; c < nc; c++) { int n = live_catalog(c, NULL, NULL); if (n > 0) tot += n; }
    static float lww; static unsigned lg;
    if (!lww || lg != i18n_gen()) { lg = i18n_gen(); lww = text_width(T("LIVE"), 20, 700, 3.0f); }
    float lh0 = text_line_height(20);
    float dx = rtl ? x - 6 : x + 6;
    gfx_circle(dx, y + lh0 * 0.5f, 5.5f, RGB(0xe5, 0x39, 0x35));
    float lx = rtl ? x - 20 : x + 20;
    text_draw(T("LIVE"), lx, y, 20, 700, DS_TEXT_1, 3.0f, 0, align);
    char nb[16], cb[16], line[160];
    snprintf(nb, sizeof nb, "%d", tot);
    snprintf(cb, sizeof cb, "%d", nc);
    snprintf(line, sizeof line, "%s  \xc2\xb7  %s", T1("{n} channels", "n", nb), nc == 1 ? T("1 catalog") : T1("{n} catalogs", "n", cb));
    text_draw(tot ? line : T("Loading channels\xe2\x80\xa6"), rtl ? lx - lww - 18 : lx + lww + 18,
              y + lh0 * 0.5f - text_line_height(22) * 0.5f, 22, 400, DS_TEXT_2, 0.2f, nameW, align);
    y += lh0 + 16;
    y += livewall_word(x, y, 108, nameW, align) + 18;
    if (y + tok->heroDescLh <= ops->rows_top(ops->board) - 10)
      text_draw(T("All your live add-ons, in one place."), x, y, (int)tok->heroDescPx, 400, WHITE_A(224), 0, nameW, align);
    gfx_offset_pop();
    gfx_opacity_pop();
    return;
  }

  int chan = live_type(h->type);
  float metaH = text_line_height(CL_META_PX) > 34 ? text_line_height(CL_META_PX) : 34;
  float artH = tok->heroMaxLogoH, artTop = y;
  if (!chan && h->homeName > 1) namePx = 56;

  /* Crisp eyebrow with subtle accent resume dot + cached "Ends at HH:MM" */
  if (!chan) {
    char eb[160] = "";
    int isRes = (h->vEp && h->vEp[0]);
    char endS[48] = "";
    if (h->it && h->it->metaLine[0]) {
      int rtMin = sb_runtime_min(h->it->metaLine);
      if (rtMin > 0 && rtMin < 600) {
        if (h->it->cw && h->it->progress > 0.01f && h->it->progress < 0.98f)
          rtMin = (int)((float)rtMin * (1.0f - h->it->progress) + 0.5f);
        if (rtMin >= 2) {
          time_t nowT = time(NULL);
          long curM = (long)(nowT / 60);
          int h12 = !strcmp(store_get("clockFormat", "24"), "12");
          static int cRm = -1, cH12 = -1; static long cM = -1; static unsigned cLg; static char cBuf[48];
          if (rtMin != cRm || curM != cM || h12 != cH12 || cLg != i18n_gen()) {
            cRm = rtMin; cM = curM; cH12 = h12; cLg = i18n_gen();
            time_t et = nowT + (time_t)rtMin * 60;
            struct tm lt; memset(&lt, 0, sizeof lt); localtime_r(&et, &lt);
            char hm[16];
            if (h12) { int hr = lt.tm_hour % 12; if (!hr) hr = 12; snprintf(hm, sizeof hm, "%d:%02d %s", hr, lt.tm_min, lt.tm_hour >= 12 ? "PM" : "AM"); }
            else snprintf(hm, sizeof hm, "%02d:%02d", lt.tm_hour, lt.tm_min);
            snprintf(cBuf, sizeof cBuf, "%s", T1("Ends at {t}", "t", hm));
          }
          snprintf(endS, sizeof endS, "%s", cBuf);
        }
      }
    }
    if (isRes) {
      if (h->vLeft && h->vLeft[0] && endS[0]) snprintf(eb, sizeof eb, "%s  \xc2\xb7  %s  \xc2\xb7  %s", h->vEp, h->vLeft, endS);
      else if (h->vLeft && h->vLeft[0]) snprintf(eb, sizeof eb, "%s  \xc2\xb7  %s", h->vEp, h->vLeft);
      else if (endS[0]) snprintf(eb, sizeof eb, "%s  \xc2\xb7  %s", h->vEp, endS);
      else snprintf(eb, sizeof eb, "%s", h->vEp);
    } else {
      time_t now = time(NULL);
      struct tm tmb, *tmv = localtime_r(&now, &tmb);
      int hr = tmv ? tmv->tm_hour : 19;
      const char *gk = (hr >= 5 && hr < 12) ? "Good morning" : (hr >= 12 && hr < 18) ? "Good afternoon" : (hr >= 18 && hr < 23) ? "Good evening" : "Good night";
      if (endS[0]) snprintf(eb, sizeof eb, "%s  \xc2\xb7  %s", T(gk), endS);
      else snprintf(eb, sizeof eb, "%s", T(gk));
    }
    if (eb[0]) {
      float ey = 84.0f, elh = text_line_height(16);
      float ex = x;
      if (isRes) {
        gfx_circle(rtl ? ex - 5.0f : ex + 5.0f, ey + elh * 0.5f, 4.5f, ACC2 | 0xff000000u);
        ex += rtl ? -16.0f : 16.0f;
      }
      text_draw(eb, ex, ey, 16, isRes ? 600 : 500, isRes ? WHITE_A(242) : WHITE_A(176), 0.7f, nameW, align);
    }
  }

  gfx_opacity_push(h->titleA);
  {
    int hasLogo = ops->logo_fit(h->logo, tok->heroMaxLogoW, artH, &lw, &lh, &lt);
    if (hasLogo) {
      ops->head_draw(ops->board, x, chan ? y + lh : artTop + artH, tok->heroMaxLogoW, artH, namePx, nameN, 1.0f);
      y = chan ? y + lh : artTop + artH;
    } else {
      float bot = chan ? y + (h->homeName > 1 ? 2 : 1) * namePx * 1.04f : artTop + artH;
      ops->head_draw(ops->board, x, bot, nameW, artH, namePx, nameN, 1.0f);
      y = bot;
    }
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  if (chan) {
    y += 26;
    float cw = ops->chan_mark(h, x, y, 1.18f, 0, 0), ch = 36 * 1.18f, cx0 = rtl ? x - cw : x;
    char cb[96]; ops->chan_cat(h->id, cb, sizeof cb);
    if (cb[0]) text_draw(cb, rtl ? cx0 - 20 : cx0 + cw + 20, y + ch / 2 - text_line_height(24) / 2, 24, 400, WHITE_A(218), 0.2f, nameW - cw - 20, align);
    gfx_opacity_pop();
    ops->play_line(ops->board, h->it, x, ops->rows_top(ops->board) - 22 - ops->play_h(24), 24, h->titleA, align);
    gfx_offset_pop();
    gfx_opacity_pop();
    return;
  }

  int pl = ops->play_pill(ops->board);
  float pTop = ops->rows_top(ops->board) - 22 - ops->play_h(24);
  y += 14;
  meta_draw_p(h->mp, x, y, WHITE_A(222), align);
  y += metaH;
  { float bdgH = hero_badges_draw(h->it, x, y + 2.0f, align, 16, 0); if (bdgH > 0) y += bdgH + 8.0f; }
  float castH = 0;
  if (h->castLine && h->castLine[0]) {
    char cl[240]; snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
    text_draw(cl, x, y + 3.0f, 20, 400, WHITE_A(182), 0, nameW, align);
    castH = text_line_height(20) + 10.0f;
    y += castH;
  }
  y += 6;
  {
    int px, n; float lh2; const char *dt;
    float room = (pTop - 18.0f) - y;
    if (room < 0.0f) room = 0.0f;
    ops->cl_desc_fit(h->desc, room, &px, &lh2, &n, &dt);
    if (px > 24) px = 24;
    if (lh2 > 34.0f) lh2 = 34.0f;
    int maxFit = (int)(room / lh2);
    if (n > maxFit) n = maxFit;
    if (n > 2 && castH > 0.0f) n = 2; /* Keep generous breathing gap between Cast, Synopsis & Play pill */
    if (n > 0) text_draw_wrapped(dt, x, y, nameW, n, px, 400, WHITE_A(234), 0, align, lh2);
  }
  if (pl || h->ctaFocus >= 0) {
    gfx_opacity_pop();
    int res = h->it && h->it->cw && h->it->progress > 0;
    float pH = 52.0f;
    const char *pLb = T(res ? "Resume" : "Play");
    float pW = home_cta_button(x, pTop, pH, pLb, "play", 1, h->ctaFocus == 0, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? x - pW : x, pTop, pW, pH, 0);
    float dX = rtl ? x - pW - 12.0f : x + pW + 12.0f;
    float dW = home_cta_button(dX, pTop, pH, T("Details"), NULL, 0, h->ctaFocus == 1, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? dX - dW : dX, pTop, dW, pH, 1);
    float lX = rtl ? dX - dW - 12.0f : dX + dW + 12.0f;
    int inLib = h->it && lib_has(h->it->id);
    float lW = home_cta_button(lX, pTop, pH, T(inLib ? "In Library" : "Library"), inLib ? "check" : "plus", 0, h->ctaFocus == 2, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? lX - lW : lX, pTop, lW, pH, 3);
    gfx_opacity_push(h->metaA);
  }
  gfx_opacity_pop();
  gfx_offset_pop();
  gfx_opacity_pop();
}
