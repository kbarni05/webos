/* Cinema Home layout module — full-bleed widescreen editorial gallery. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/img.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

#define CI_BL(px) ((px) * 0.97f)

void home_cinema_veils(float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  uint32_t pg = tok->pageBg & 0x00ffffffu;
  float m = 1.0f - 0.5f * btr_melt();
  int rtl = app_rtl();
  uint32_t v0 = pg | ((uint32_t)(255.0f * tok->scrimLeftAlpha * a * m) << 24);
  if (!rtl) gfx_rrect_h(0, 0, tok->scrimLeftW, SB_H, 0, v0, pg);
  else gfx_rrect_h(SB_W - tok->scrimLeftW, 0, tok->scrimLeftW, SB_H, 0, pg, v0);
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, pg, pg | ((uint32_t)(255.0f * tok->scrimBotAlpha * a) << 24));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
}

void home_cinema_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float x = rtl ? SB_W - tok->heroPadX : tok->heroPadX, W = tok->heroMaxW;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID), resume = h->it->cw && h->it->progress > 0;
  int dn = 0, dpx = 24; float dw = W, dlh = 30;
  const char *dd = !chan && !all ? h->desc : "";
  ops->ci_desc_fit(dd, &dpx, &dw, &dlh, &dn);
  float castH = (!chan && !all && h->castLine && h->castLine[0]) ? text_line_height(22) + 8.0f : 0.0f;
  float dBoxH = dn ? dn * dlh : 0;
  float plH = ops->play_pill(ops->board) ? ops->play_h(26) + 30 : 0;
  float bot = ops->ci_base() - 56, blk = castH + dBoxH + plH + (resume && !plH ? 20 : 0);
  float dTop = bot - (blk > 30 ? blk : 30), fBase = dTop - 14, hBot = fBase - CI_BL(28) - 24;

  gfx_opacity_push(h->alpha);
  float top;
  if (all) { gfx_opacity_push(h->titleA); top = hBot - 112; livewall_word(x, top, 112, W, al); gfx_opacity_pop(); }
  else if (chan) {
    int nl = text_wrap_count(h->name, W, 2, 80, 800, -1.6f); if (nl < 1) nl = 1;
    top = hBot - nl * 80 * 1.04f;
    gfx_opacity_push(h->titleA);
    text_draw_wrapped(h->name, x, top, W, 2, 80, 800, WHITE_A(255), -1.6f, al, 80 * 1.04f);
    gfx_opacity_pop();
  } else top = ops->head_draw(ops->board, x, hBot, tok->heroMaxLogoW, tok->heroMaxLogoH, 80, 2, h->titleA);

  if (chan || all) {
    gfx_opacity_push(h->titleA);
    ops->chan_mark(h, x, top - 22 - 36, 1.0f, 0, 0);
    gfx_opacity_pop();
  }
  gfx_opacity_push(h->titleA);
  {
    float fy = fBase - CI_BL(28);
    float fw = ops->facts_draw(ops->board, h->mpL, x, fy, 28, WHITE_A(225), resume && plH ? W - 300 : W, 1);
    if (resume && plH) ops->progress_draw(rtl ? x - fw - 28 : x + fw + 28, fy + text_line_height(28) / 2.0f - 3, 240, h->it->progress, 1);
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  {
    float dy = dTop;
    if (castH > 0) {
      char cl[240]; snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
      text_draw(cl, x, dy, 22, 500, WHITE_A(196), 0, dw, al);
      dy += castH;
    }
    if (dn) text_draw_wrapped(dd, x, dy, dw, dn, dpx, 500, WHITE_A(244), 0, al, dlh);
  }
  if (plH > 0) {
    gfx_opacity_pop();
    ops->play_line(ops->board, h->it, x, bot - ops->play_h(26), 26, h->titleA, al);
    gfx_opacity_push(h->metaA);
  }
  if (resume && !plH) ops->progress_draw(x, dTop + castH + dBoxH + 14, 360, h->it->progress, 1);
  gfx_opacity_pop();
  gfx_opacity_pop();
}

void home_cinema_card_words(const HomeHostOps *ops, int shape, int idx, const Item *it, float x, float y, float w, float h) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float pad = 16, sx = rtl ? x + w - pad : x + pad;
  gfx_rrect_v(x, y + h * 0.40f, w, h * 0.60f, CARD_R, BLACK_A(0), BLACK_A(225));
  char lu[512]; sb_logo_of(it, lu, sizeof lu);
  float lw, lh; GLuint lt;
  if (lu[0] && !img_failed(lu) && ops->logo_fit(lu, w * 0.55f, h * 0.3f, &lw, &lh, &lt))
    gfx_image(lt, rtl ? sx - lw : sx, y + h - pad - lh, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
  else
    text_draw(card_loc_name(it), sx, y + h - pad - text_line_height(26), 26, 800, WHITE_A(255), -0.5f, w - 2 * pad, al);
  if (shape && idx >= 0 && idx < 10) {
    char nb[4]; snprintf(nb, sizeof nb, "%d", idx + 1);
    text_draw(nb, rtl ? x + w - 12 : x + 16, y + 6, 64, 800, BLACK_A(110), -1.0f, 0, al);
    text_draw(nb, rtl ? x + w - 14 : x + 14, y + 4, 64, 800, WHITE_A(245), -1.0f, 0, al);
  }
}
