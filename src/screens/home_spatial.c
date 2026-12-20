/* Spatial Home layout module — 2-pane frosted Liquid Glass shell with real FBO refraction.
 * Reference-aligned geometry: primary glass pane on leading side (inset hero + 4 rich play-orb cards),
 * companion glass pane on trailing side (Trending 16:9 cards + Continue Watching list). */
#include "screens/home_layouts.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/shared.h"

extern void app_liquid_glass(float x, float y, float w, float h, float r, float k, int seed);

void home_spatial_veils(uint32_t themeCol, float a, float *outK) {
  if (a <= 0.003f) { if (outK) *outK = 0; return; }
  const LayoutTokens *tok = home_tokens(LY_SPATIAL);
  float k = a * (1.0f - 0.35f * btr_melt());
  if (outK) *outK = k;
  int rtl = app_rtl();
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(tok->pageBg, 0.62f * k));
  float cx = rtl ? SB_W * 0.72f : SB_W * 0.28f;
  gfx_alpha_tex(gfx_radial_tex(), cx - 1200, -520, 2400, 1800, col_alpha(themeCol, 0.28f * k));
  gfx_alpha_tex(gfx_radial_tex(), (rtl ? SB_W * 0.22f : SB_W * 0.78f) - 1000, 320, 2000, 1400,
                col_alpha(col_mix(themeCol, WHITE_A(255), 0.16f), 0.12f * k));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * k)), BLACK_A(0));
}

  /* Real blurred liquid-glass panel reusing core/app.c's whole-page lgF FBO (only allocated while Spatial or Studio is active). */
void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  const LayoutTokens *tok = home_tokens(LY_SPATIAL);
  gfx_shadow(x, y + 12, w, h, r, 38, BLACK_A((int)(130 * a)));
  app_liquid_glass(x, y, w, h, r, a, seed);
  gfx_rrect(x, y, w, h, r, col_alpha(tok->pageBg, tok->glassFillAlpha * a));
  /* Multi-layer optical bevel: top sheen + inner cool edge + bottom shadow lip */
  gfx_rrect_v(x, y, w, h * 0.36f, r, WHITE_A((int)(255.0f * tok->glassSpecAlpha * a)), WHITE_A(0));
  gfx_rrect_h(x + r * 0.55f, y + 1.0f, w - r * 1.1f, 1.8f, 0.9f,
              WHITE_A((int)(255.0f * (tok->glassEdgeAlpha + 0.08f) * a)), WHITE_A((int)(18.0f * a)));
  gfx_rrect_h(x + r * 0.7f, y + h - 2.0f, w - r * 1.4f, 1.2f, 0.6f,
              BLACK_A((int)(90.0f * a)), BLACK_A((int)(12.0f * a)));
  gfx_ring(x, y, w, h, r, 1.35f, WHITE_A((int)(255.0f * tok->glassEdgeAlpha * a)));
}
