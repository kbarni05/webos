/* Showcase Home layout module (stored ID "6") — Kinetic Coverflow poster stage.
 * Zero horizontal-shelf template: top row switcher pill tabs, oversized centered hero poster
 * with progressively scaled & dimmed flanking neighbors, and crisp centered caption below. */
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

void home_gallery_veils(uint32_t themeCol, float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_GALLERY);
  float m = 1.0f - 0.78f * btr_melt();
  uint32_t pg = tok->pageBg & 0x00ffffffu;
  /* Calm museum/gallery midnight wash with a huge dynamic-accent halo + OLED floor reflection glow */
  gfx_rect(0, 0, SB_W, SB_H, pg | ((uint32_t)(214.0f * a * m) << 24));
  gfx_alpha_tex(gfx_radial_tex(), SB_W * 0.5f - 900.0f, 80.0f, 1800.0f, 940.0f,
                col_alpha(themeCol, 0.36f * a * m));
  gfx_alpha_tex(gfx_radial_tex(), SB_W * 0.5f - 480.0f, 640.0f, 960.0f, 240.0f,
                col_alpha(col_mix(themeCol, WHITE_A(255), 0.25f), 0.22f * a * m));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, pg, pg | ((uint32_t)(250.0f * a * m) << 24));
}

void home_gallery_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  /* Showcase draws its centered hero caption inside the Coverflow stage renderer in board.c */
  (void)ops;
  (void)h;
}

void home_gallery_wide_card(const HomeHostOps *ops, const Item *it, const CardPrep *cp, float x, float y, float cw, float ch, int bold, uint32_t accent) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  char bu[512]; const char *art = (cp && cp->art[0]) ? cp->art : sb_bg_mid(it, bu, sizeof bu);
  GLuint t = art[0] && !img_shaped_failed(art, (int)cw, (int)ch, 26, 1) ? img_get_shaped(art, (int)cw, (int)ch, 26, 1) : 0;
  if (t) ph_picture(t, x, y, cw, ch, 26, WHITE_A(255));
  else card_standin(it, x, y, cw, ch, 26, 1, 0);
  if (cp && cp->left[0]) {
    float lw0 = text_width(cp->left, 18, 700, 0.2f) + 22, lh0 = 30, bx = rtl ? x + 14 : x + cw - 14 - lw0;
    gfx_rrect(bx, y + 14, lw0, lh0, lh0 * 0.5f, RGBA(10, 14, 22, 220));
    gfx_ring(bx, y + 14, lw0, lh0, lh0 * 0.5f, 1.0f, WHITE_A(48));
    text_draw(cp->left, bx + lw0 * 0.5f, y + 14 + lh0 * 0.5f - text_line_height(18) * 0.5f, 18, 700, WHITE_A(250), 0.2f, 0, ALIGN_CENTER);
  }
  if (it->progress > 0) {
    float bw = cw - 28.0f, pw = bw * clampf(it->progress, 0, 1);
    gfx_rrect(x + 14, y + ch - 18, bw, 7, 3.5f, WHITE_A(75));
    if (pw >= 1) gfx_rrect(rtl ? x + 14 + bw - pw : x + 14, y + ch - 18, pw, 7, 3.5f, col_mix(accent, WHITE_A(255), 0.16f) | 0xff000000u);
  }
  if (bold) {
    char ep[24] = "";
    ops->ep_tag(it, ep, sizeof ep);
    if (ep[0]) {
      float ew = text_width(ep, 16, 800, 0.8f) + 22;
      float ex = rtl ? x + cw - 14 - ew : x + 14;
      gfx_rrect(ex, y + 14, ew, 28, 14, col_alpha(accent | 0xff000000u, 0.92f));
      text_draw(ep, ex + ew * 0.5f, y + 28 - text_line_height(16) * 0.5f, 16, 800, ACC_FG, 0.8f, 0, ALIGN_CENTER);
    }
  }
  (void)al;
}

void home_gallery_poster_footer(const Item *it, float x, float y, float cw, float ch, int bold) {
  (void)it; (void)x; (void)y; (void)cw; (void)ch; (void)bold;
}
