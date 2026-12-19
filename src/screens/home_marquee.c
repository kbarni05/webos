/* Marquee Home layout module — bold billboard hero, glass eyebrow pill, tight shelves & Top 10 ranking. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_marquee_veils(float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  float m = 1.0f - 0.45f * btr_melt();
  int rtl = app_rtl();
  uint32_t base = tok->pageBg & 0x00ffffffu;
  uint32_t v0 = base | ((uint32_t)(255.0f * tok->scrimLeftAlpha * a * m) << 24);
  if (!rtl) gfx_rrect_h(0, 0, tok->scrimLeftW, SB_H, 0, v0, base);
  else gfx_rrect_h(SB_W - tok->scrimLeftW, 0, tok->scrimLeftW, SB_H, 0, base, v0);
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, base, base | ((uint32_t)(255.0f * tok->scrimBotAlpha * a) << 24));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
}

void home_marquee_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float bot = ops->rows_top(ops->board) - 24.0f;
  FxRect box = fx_pad(fx_rect(0, 0, SB_W, bot), tok->heroPadX, 0, tok->heroPadX, 0);
  float x = fx_anchor_x(box, rtl), W = tok->heroMaxW;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID), resume = h->it->cw && h->it->progress > 0;
  float pH = ops->play_h(26);
  FxRect cta = fx_take_bot(&box, pH, 20.0f);

  gfx_opacity_push(h->alpha);
  int dn = 0;
  const char *dd = !chan && !all ? ops->desc_fit_w(h->desc, W, 2, (int)tok->heroDescPx, 500, &dn) : "";
  FxRect descR = fx_take_bot(&box, dn ? dn * tok->heroDescLh : 0.0f, 0.0f);
  float castH = (!chan && !all && h->castLine && h->castLine[0]) ? text_line_height(21) + 8.0f : 0.0f;
  FxRect castR = fx_take_bot(&box, castH, 0.0f);
  FxRect factR = fx_take_bot(&box, 42.0f, 16.0f);
  float hBot = box.y + box.h;

  gfx_opacity_push(h->titleA);
  float top;
  if (all) { top = hBot - 96; livewall_word(x, top, 96, W, al); }
  else if (chan) {
    int nl = text_wrap_count(h->name, W, 2, 70, 800, -1.4f); if (nl < 1) nl = 1;
    top = hBot - nl * 74;
    text_draw_wrapped(h->name, x, top, W, 2, 70, 800, WHITE_A(255), -1.4f, al, 74);
  } else top = ops->head_draw(ops->board, x, hBot, tok->heroMaxLogoW, tok->heroMaxLogoH, 70, 2, 1.0f);

  if (chan || all) ops->chan_mark(h, x, top - 44, 0.95f, 0, 0);
  else if (h->kick && h->kick[0]) {
    float kw = text_width(h->kick, 16, 700, 1.4f);
    if (kw > W - 56) kw = W - 56;
    float bw0 = kw + 48, bx0 = rtl ? x - bw0 : x, by0 = top - 38;
    gfx_rrect(bx0, by0, bw0, 30, 15, RGBA(255, 255, 255, 22));
    gfx_ring(bx0, by0, bw0, 30, 15, 1.0f, col_alpha(ACC | 0xff000000u, 0.55f));
    gfx_circle(rtl ? bx0 + bw0 - 18 : bx0 + 18, by0 + 15, 4.5f, col_mix(ACC, WHITE_A(255), 0.25f) | 0xff000000u);
    text_draw(h->kick, rtl ? bx0 + bw0 - 30 : bx0 + 30, by0 + 15 - text_line_height(16) * 0.5f, 16, 700, WHITE_A(235), 1.4f, W - 56, al);
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  float fw = ops->facts_draw(ops->board, h->mpL, x, factR.y, 26, WHITE_A(238), resume ? W - 260 : W, 1);
  if (resume) ops->progress_draw(rtl ? x - fw - 24 : x + fw + 24, factR.y + text_line_height(26) * 0.5f - 3, 210, h->it->progress, 1);
  if (castH > 0) {
    char cl[240]; snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
    text_draw(cl, x, castR.y, 21, 500, WHITE_A(196), 0, W, al);
  }
  if (dn) text_draw_wrapped(dd, x, descR.y, W, dn, (int)tok->heroDescPx, 500, WHITE_A(240), 0, al, tok->heroDescLh);
  gfx_opacity_pop();

  if (!all) ops->hero_pill_row(ops->board, h->it, x, cta.y, 26, WHITE_A(248), RGBA(14, 14, 18, 255), T("Details"), h->titleA, al);
  gfx_opacity_pop();
}

void home_marquee_row_title(const char *title, int shape, float y, float gScale, int titlePx, int rtl) {
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  float tx = rtl ? SB_W - tok->sideMargin : tok->sideMargin;
  float ty = y + tok->titleGapTop * gScale;
  if (shape) {
    const char *t10 = "TOP 10";
    float bw = text_width(t10, 14, 800, 1.4f) + 20, bh = 26, bx = rtl ? tx - bw : tx;
    gfx_rrect(bx, ty + 4, bw, bh, 13, col_alpha(ACC | 0xff000000u, 0.90f));
    text_draw(t10, bx + bw * 0.5f, ty + 4 + bh * 0.5f - text_line_height(14) * 0.5f, 14, 800, ACC_FG, 1.4f, 0, ALIGN_CENTER);
    text_draw(title, rtl ? bx - 12 : bx + bw + 12, ty, titlePx, 800, WHITE_A(250), -0.4f, SB_W - 220, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  } else {
    text_draw(title, tx, ty, titlePx, 800, WHITE_A(245), -0.4f, SB_W - 112, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  }
}

void home_marquee_top10_num(int idx, float x, float y, float cw, float ch, uint32_t accent, int rtl) {
  if (idx < 0 || idx >= 10) return;
  char nb[4]; snprintf(nb, sizeof nb, "%d", idx + 1);
  float nx = rtl ? x + cw + 4.0f : x - 8.0f;
  float ny = y + ch - 196.0f;
  int aln = rtl ? ALIGN_LEFT : ALIGN_RIGHT;
  int fpx = idx == 9 ? 156 : 196;
  if (idx == 9) ny += 26.0f;
  text_draw(nb, nx + (rtl ? 3 : -3), ny + 4, fpx, 900, RGBA(0, 0, 0, 210), -6.0f, 0, aln);
  text_draw(nb, nx, ny, fpx, 900, RGBA(24, 24, 30, 240), -6.0f, 0, aln);
  text_draw(nb, nx + (rtl ? -2 : 2), ny - 2, fpx, 900, col_mix(accent, WHITE_A(255), 0.72f) | 0xe6000000u, -6.0f, 0, aln);
  text_draw(nb, nx, ny, fpx, 900, RGBA(18, 18, 24, 255), -6.0f, 0, aln);
}
