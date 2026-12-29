/* Classic Home layout module — Apple TV+ / Infuse full-bleed hero:
 * luminous photography, balanced left scrim, crisp Regular (400) body, cohesive 10-foot TV scale. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "core/store.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/icon.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CL_HERO_Y 156.0f
#define CL_META_PX 29

void home_classic_hero(const HomeHostOps *ops, const HomeHeroData *h, float yOffset) {
  const LayoutTokens *tok = home_tokens(LY_CLASSIC);
  int rtl = app_rtl(), align = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float x = rtl ? SB_W - tok->heroPadX : tok->heroPadX;
  float y = CL_HERO_Y;
  float nameW = tok->heroMaxW;
  int namePx = 68, nameN = 2;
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
  float metaH = text_line_height(CL_META_PX) > 36 ? text_line_height(CL_META_PX) : 36;
  float artH = tok->heroMaxLogoH, artTop = y;
  if (!chan && h->homeName > 1) namePx = 58;

  /* Grounded cinema eyebrow capsule: readable over any bright or dark artwork (zero floating raw text) */
  if (!chan) {
    int isRes = (h->vEp && h->vEp[0]);
    int showGreet = strcmp(store_get("heroGreeting", "true"), "false") != 0;
    int showEnd = !strcmp(store_get("showEndsAt", "all"), "all");
    char leftS[120] = "", endS[48] = "";
    if (showEnd && h->it && h->it->metaLine[0]) {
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
      if (h->vLeft && h->vLeft[0]) snprintf(leftS, sizeof leftS, "%s  \xc2\xb7  %s", h->vEp, h->vLeft);
      else snprintf(leftS, sizeof leftS, "%s", h->vEp);
    } else if (showGreet) {
      time_t now = time(NULL);
      struct tm tmb, *tmv = localtime_r(&now, &tmb);
      int hr = tmv ? tmv->tm_hour : 19;
      const char *gk = (hr >= 5 && hr < 12) ? "Good morning" : (hr >= 12 && hr < 18) ? "Good afternoon" : (hr >= 18 && hr < 23) ? "Good evening" : "Good night";
      snprintf(leftS, sizeof leftS, "%s", T(gk));
    }
    int hasProg = isRes && h->it && h->it->progress > 0.01f && h->it->progress < 0.99f;
    if (leftS[0] || endS[0]) {
      float ey = 104.0f, ch = 44.0f, cy = ey + ch * 0.5f, pad = 18.0f;
      float elh = text_line_height(22);
      float dotW = isRes ? 18.0f : 0.0f;
      float lw0 = leftS[0] ? text_width(leftS, 22, 600, 0.2f) : 0.0f;
      float progW = hasProg ? (14.0f + 72.0f) : 0.0f;
      float divW = (leftS[0] && endS[0]) ? 27.0f : 0.0f;
      float ew0 = endS[0] ? (20.0f + 8.0f + text_width(endS, 22, 500, 0.2f)) : 0.0f;
      float cw = pad * 2.0f + dotW + lw0 + progW + divW + ew0;
      if (cw > nameW) cw = nameW;
      float bx = rtl ? x - cw : x;
      gfx_shadow(bx, ey + 4.0f, cw, ch, ch * 0.5f, 14.0f, BLACK_A(96));
      gfx_rrect(bx, ey, cw, ch, ch * 0.5f, RGBA(11, 12, 16, 216));
      gfx_rrect_v(bx, ey, cw, ch * 0.50f, ch * 0.5f, WHITE_A(12), WHITE_A(0));
      gfx_ring(bx, ey, cw, ch, ch * 0.5f, 1.0f, isRes ? WHITE_A(62) : WHITE_A(38));
      float cx0 = bx + pad;
      if (isRes) {
        gfx_circle(cx0 + 5.0f, cy, 5.0f, ACC2 | 0xff000000u);
        cx0 += dotW;
      }
      if (leftS[0]) {
        text_draw(leftS, cx0, cy - elh * 0.5f, 22, 600, WHITE_A(250), 0.2f, 0, ALIGN_LEFT);
        cx0 += lw0;
      }
      if (hasProg) {
        cx0 += 14.0f;
        gfx_rrect(cx0, cy - 2.5f, 72.0f, 5.0f, 2.5f, WHITE_A(48));
        float fw = 72.0f * h->it->progress;
        if (fw > 2.5f) gfx_rrect(cx0, cy - 2.5f, fw, 5.0f, 2.5f, WHITE_A(240));
        cx0 += 72.0f;
      }
      if (leftS[0] && endS[0]) {
        gfx_rect(cx0 + 13.0f, cy - 9.0f, 1.5f, 18.0f, WHITE_A(48));
        cx0 += divW;
      }
      if (endS[0]) {
        icon_draw("st_clock", cx0, cy - 10.0f, 20.0f, WHITE_A(212));
        text_draw(endS, cx0 + 28.0f, cy - elh * 0.5f, 22, 500, WHITE_A(238), 0.2f, 0, ALIGN_LEFT);
      }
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
  float pH = 60.0f;
  float pTop = ops->rows_top(ops->board) - 16.0f - pH;
  y += 12.0f;
  meta_draw_p(h->mp, x, y, WHITE_A(242), align);
  y += metaH;
  { float bdgH = hero_badges_draw(h->it, x, y + 4.0f, align, 21, (!h->mp || !h->mp->imdb[0]) ? 1 : 0); if (bdgH > 0) y += bdgH + 10.0f; }
  float castH = 0;
  if (h->castLine && h->castLine[0]) {
    const char *sl = T("Starring");
    char sp[48]; snprintf(sp, sizeof sp, "%s:", sl);
    float spW = text_width(sp, 24, 600, 0.2f);
    if (!rtl && spW + 24.0f < nameW) {
      text_draw(sp, x, y + 2.0f, 24, 600, WHITE_A(170), 0.2f, 0, ALIGN_LEFT);
      text_draw(h->castLine, x + spW + 10.0f, y + 2.0f, 24, 500, WHITE_A(236), 0, nameW - spW - 10.0f, ALIGN_LEFT);
    } else {
      char cl[240]; snprintf(cl, sizeof cl, "%s: %s", sl, h->castLine);
      text_draw(cl, x, y + 2.0f, 24, 500, WHITE_A(226), 0, nameW, align);
    }
    castH = text_line_height(24) + 7.0f;
    y += castH;
  }
  y += 4.0f;
  {
    int px, n; float lh2; const char *dt;
    float room = (pTop - 10.0f) - y;
    if (room < 0.0f) room = 0.0f;
    ops->cl_desc_fit(h->desc, room, &px, &lh2, &n, &dt);
    if (px > 27) px = 27;
    if (lh2 > 37.0f) lh2 = 37.0f;
    int maxFit = (int)(room / lh2);
    if (n > maxFit) n = maxFit;
    if (n > 2 && castH > 0.0f) n = 2; /* Keep generous breathing gap between Cast, Synopsis & Play pill */
    if (n > 0) text_draw_wrapped(dt, x, y, nameW, n, px, 400, WHITE_A(240), 0, align, lh2);
  }
  if (pl || h->ctaFocus >= 0) {
    gfx_opacity_pop();
    int res = h->it && h->it->cw && h->it->progress > 0;
    const char *pLb = T(res ? "Resume" : "Play");
    float pW = home_cta_button(x, pTop, pH, pLb, "play", 1, h->ctaFocus == 0, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? x - pW : x, pTop, pW, pH, 0);
    float dX = rtl ? x - pW - 14.0f : x + pW + 14.0f;
    float dW = home_cta_button(dX, pTop, pH, T("Details"), NULL, 0, h->ctaFocus == 1, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? dX - dW : dX, pTop, dW, pH, 1);
    float lX = rtl ? dX - dW - 14.0f : dX + dW + 14.0f;
    int inLib = h->it && lib_has(h->it->id);
    float lW = home_cta_button(lX, pTop, pH, T(inLib ? "In Library" : "Library"), inLib ? "check" : "plus", 0, h->ctaFocus == 2, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? lX - lW : lX, pTop, lW, pH, 3);
    float sX = rtl ? lX - lW - 14.0f : lX + lW + 14.0f;
    float sW = home_cta_button(sX, pTop, pH, NULL, "pf_shuffle", 0, h->ctaFocus == 3, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? sX - sW : sX, pTop, sW, pH, 4);
    gfx_opacity_push(h->metaA);
  }
  gfx_opacity_pop();
  gfx_offset_pop();
  gfx_opacity_pop();
}
