/* Classic Home layout module — refined original Stremio Origin layout. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CL_HERO_Y 100.0f
#define CL_META_PX 25

void home_classic_hero(const HomeHostOps *ops, const HomeHeroData *h, float yOffset) {
  const LayoutTokens *tok = home_tokens(LY_CLASSIC);
  int rtl = app_rtl(), align = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float x = rtl ? SB_W - tok->heroPadX : tok->heroPadX;
  float y = CL_HERO_Y + 8.0f;
  float nameW = tok->heroMaxW;
  int namePx = 76, nameN = 2;
  float lw, lh; GLuint lt;

  gfx_opacity_push(h->alpha);
  gfx_offset_push(0, yOffset);

  if (!strcmp(h->id, LIVE_ALL_ID)) {
    int tot = 0, nc = live_catalogs();
    for (int c = 0; c < nc; c++) { int n = live_catalog(c, NULL, NULL); if (n > 0) tot += n; }
    static float lww; static unsigned lg;
    if (!lww || lg != i18n_gen()) { lg = i18n_gen(); lww = text_width(T("LIVE"), 24, 800, 4.0f); }
    float lh0 = text_line_height(24), pu = 0.5f + 0.5f * sinf((float)app_now() * 3.0f);
    float dx = rtl ? x - 8 : x + 8;
    gfx_circle(dx, y + lh0 / 2, 8 + 7 * pu, RGBA(0xff, 0x3b, 0x3b, (int)(70 * (1 - pu))));
    gfx_circle(dx, y + lh0 / 2, 8, RGB(0xff, 0x3b, 0x3b));
    float lx = rtl ? x - 30 : x + 30;
    text_draw(T("LIVE"), lx, y, 24, 800, WHITE_A(255), 4.0f, 0, align);
    char nb[16], cb[16], line[160];
    snprintf(nb, sizeof nb, "%d", tot);
    snprintf(cb, sizeof cb, "%d", nc);
    snprintf(line, sizeof line, "%s  \xc2\xb7  %s", T1("{n} channels", "n", nb), nc == 1 ? T("1 catalog") : T1("{n} catalogs", "n", cb));
    text_draw(tot ? line : T("Loading channels\xe2\x80\xa6"), rtl ? lx - lww - 22 : lx + lww + 22,
              y + lh0 / 2 - text_line_height(26) / 2, 26, 500, WHITE_A(190), 0.5f, nameW, align);
    y += lh0 + 14;
    y += livewall_word(x, y, 112, nameW, align) + 18;
    if (y + tok->heroDescLh <= ops->rows_top(ops->board) - 10)
      text_draw(T("All your live add-ons, in one place."), x, y, (int)tok->heroDescPx, 400, WHITE_A(204), 0, nameW, align);
    gfx_offset_pop();
    gfx_opacity_pop();
    return;
  }

  int chan = live_type(h->type);
  float metaH = text_line_height(CL_META_PX) > 34 ? text_line_height(CL_META_PX) : 34;
  float artH = tok->heroMaxLogoH, artTop = y;
  if (!chan && h->homeName > 1) namePx = 56;
  /* Quiet optical resume eyebrow pill when continuing, or warm time-of-day greeting */
  if (!chan) {
    char eb[128] = "";
    int isRes = (h->vEp && h->vEp[0]);
    if (isRes) {
      if (h->vLeft && h->vLeft[0]) snprintf(eb, sizeof eb, "%s  \xc2\xb7  %s", h->vEp, h->vLeft);
      else snprintf(eb, sizeof eb, "%s", h->vEp);
    } else {
      time_t now = time(NULL);
      struct tm *tmv = localtime(&now);
      int hr = tmv ? tmv->tm_hour : 19;
      const char *gk = (hr >= 5 && hr < 12) ? "Good morning" : (hr >= 12 && hr < 18) ? "Good afternoon" : (hr >= 18 && hr < 23) ? "Good evening" : "Good night";
      snprintf(eb, sizeof eb, "%s", T(gk));
    }
    if (eb[0]) {
      float ey = 84.0f;
      float ew = text_width(eb, 14, 800, 1.2f) + 36.0f, ex = rtl ? x - ew : x;
      gfx_rrect(ex, ey, ew, 26.0f, 13.0f, RGBA(14, 15, 22, isRes ? 186 : 152));
      gfx_ring(ex, ey, ew, 26.0f, 13.0f, 1.0f, col_alpha(ACC | 0xff000000u, isRes ? 0.60f : 0.38f));
      gfx_circle(rtl ? ex + ew - 14.0f : ex + 14.0f, ey + 13.0f, 3.8f, col_mix(ACC, WHITE_A(255), 0.28f) | 0xff000000u);
      text_draw(eb, rtl ? ex + ew - 24.0f : ex + 24.0f, ey + 13.0f - text_line_height(14) * 0.5f, 14, 800, WHITE_A(isRes ? 245 : 220), 1.2f, 0, align);
      artTop = 114.0f;
      artH = 90.0f;
      y = artTop;
    }
  }

  gfx_opacity_push(h->titleA);
  {
    int hasLogo = ops->logo_fit(h->logo, tok->heroMaxLogoW, artH, &lw, &lh, &lt);
    if (hasLogo) {
      float top = ops->head_draw(ops->board, x, chan ? y + lh : artTop + artH, tok->heroMaxLogoW, artH, namePx, nameN, 1.0f);
      (void)top;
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
    y += 28;
    float cw = ops->chan_mark(h, x, y, 1.28f, 0, 0), ch = 36 * 1.28f, cx0 = rtl ? x - cw : x;
    char cb[96]; ops->chan_cat(h->id, cb, sizeof cb);
    if (cb[0]) text_draw(cb, rtl ? cx0 - 22 : cx0 + cw + 22, y + ch / 2 - text_line_height(26) / 2, 26, 500, WHITE_A(175), 0.3f, nameW - cw - 22, align);
    gfx_opacity_pop();
    ops->play_line(ops->board, h->it, x, ops->rows_top(ops->board) - 18 - ops->play_h(26), 26, h->titleA, align);
    gfx_offset_pop();
    gfx_opacity_pop();
    return;
  }

  int pl = ops->play_pill(ops->board);
  float pTop = ops->rows_top(ops->board) - 18 - ops->play_h(26);
  y += 12;
  meta_draw_p(h->mp, x, y, WHITE_A(248), align);
  y += metaH;
  float castH = 0;
  if (h->castLine && h->castLine[0]) {
    char cl[240]; snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
    text_draw(cl, x, y + 2.0f, 21, 500, WHITE_A(202), 0, nameW, align);
    castH = text_line_height(21) + 8.0f;
    y += castH;
  }
  y += 6;
  {
    int px, n; float lh2; const char *dt;
    float room = ops->cl_desc_room(ops->board) - castH;
    ops->cl_desc_fit(h->desc, room > 32.0f ? room : 32.0f, &px, &lh2, &n, &dt);
    if (n > 0) text_draw_wrapped(dt, x, y, nameW, n, px, 500, WHITE_A(242), 0, align, lh2);
  }
  if (pl) {
    gfx_opacity_pop();
    ops->play_line(ops->board, h->it, x, pTop, 26, h->titleA, align);
    gfx_opacity_push(h->metaA);
  }
  gfx_opacity_pop();
  gfx_offset_pop();
  gfx_opacity_pop();
}
