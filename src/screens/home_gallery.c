/* Editorial Home layout module (stored ID "6") — MUBI / Criterion calm charcoal gallery:
 * zero purple radial halo, zero floor glow, pure artwork + crisp typography below. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/img.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_gallery_veils(uint32_t themeCol, float a) {
  (void)themeCol;
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_GALLERY);
  float m = 1.0f - 0.78f * btr_melt();
  /* Pure matte charcoal canvas — zero purple glow or glowing floor reflection */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.90f * a * m));
  ds_scrim_neutral_top(tok->scrimTopH, tok->scrimTopAlpha * a);
  ds_scrim_neutral_bot(tok->scrimBotY, SB_H - tok->scrimBotY, tok->scrimBotAlpha * a * m);
}

void home_gallery_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  (void)ops;
  (void)h;
}

void home_gallery_wide_card(const HomeHostOps *ops, const Item *it, const CardPrep *cp, float x, float y, float cw, float ch, int bold, uint32_t accent) {
  (void)accent;
  int rtl = app_rtl();
  char bu[512]; const char *art = (cp && cp->art[0]) ? cp->art : sb_bg_mid(it, bu, sizeof bu);
  GLuint t = art[0] && !img_shaped_failed(art, (int)cw, (int)ch, 14, 1) ? img_get_shaped(art, (int)cw, (int)ch, 14, 1) : 0;
  if (t) ph_picture(t, x, y, cw, ch, 14, WHITE_A(255));
  else card_standin(it, x, y, cw, ch, 14, 1, 0);
  if (cp && cp->left[0]) {
    float lw0 = text_width(cp->left, 16, 600, 0.1f) + 20, lh0 = 28, bx = rtl ? x + 12 : x + cw - 12 - lw0;
    gfx_rrect(bx, y + 12, lw0, lh0, 6.0f, 0xCC09090Bu);
    text_draw(cp->left, bx + lw0 * 0.5f, y + 12 + lh0 * 0.5f - text_line_height(16) * 0.5f, 16, 600, DS_TEXT_1, 0.1f, 0, ALIGN_CENTER);
  }
  if (it->progress > 0) {
    ds_progress(x + 14, y + ch - 16, cw - 28.0f, 4.0f, it->progress, DS_TEXT_1);
  }
  if (bold) {
    char ep[24] = "";
    ops->ep_tag(it, ep, sizeof ep);
    if (ep[0]) {
      float ew = text_width(ep, 14, 700, 0.6f) + 18;
      float ex = rtl ? x + cw - 12 - ew : x + 12;
      gfx_rrect(ex, y + 12, ew, 26, 6.0f, 0xCC09090Bu);
      text_draw(ep, ex + ew * 0.5f, y + 25 - text_line_height(14) * 0.5f, 14, 700, DS_TEXT_1, 0.6f, 0, ALIGN_CENTER);
    }
  }
}

void home_gallery_poster_footer(const Item *it, float x, float y, float cw, float ch, int bold) {
  (void)it; (void)x; (void)y; (void)cw; (void)ch; (void)bold;
}
