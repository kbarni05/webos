/* Spatial Home layout module — frosted Liquid Glass Bento grid with real FBO refraction. */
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
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(tok->pageBg, 0.58f * k));
  float cx = rtl ? SB_W * 0.72f : SB_W * 0.28f;
  gfx_alpha_tex(gfx_radial_tex(), cx - 1200, -500, 2400, 1800, col_alpha(themeCol, 0.30f * k));
  gfx_alpha_tex(gfx_radial_tex(), (rtl ? SB_W * 0.25f : SB_W * 0.75f) - 1000, 260, 2000, 1400,
                col_alpha(col_mix(themeCol, WHITE_A(255), 0.18f), 0.14f * k));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * k)), BLACK_A(0));
}

/* Real blurred liquid-glass panel reusing core/app.c's whole-page lgF FBO (only allocated while Spatial or Studio is active). */
void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  const LayoutTokens *tok = home_tokens(LY_SPATIAL);
  gfx_shadow(x, y + 10, w, h, r, 32, BLACK_A((int)(110 * a)));
  app_liquid_glass(x, y, w, h, r, a, seed);
  gfx_rrect(x, y, w, h, r, col_alpha(tok->pageBg, tok->glassFillAlpha * a));
  gfx_rrect_v(x, y, w, h * 0.44f, r, WHITE_A((int)(255.0f * tok->glassSpecAlpha * a)), WHITE_A(0));
  gfx_rrect_h(x + r * 0.7f, y + 1.0f, w - r * 1.4f, 1.5f, 0.75f,
              WHITE_A((int)(255.0f * tok->glassEdgeAlpha * a)), WHITE_A((int)(16.0f * a)));
  gfx_ring(x, y, w, h, r, 1.3f, WHITE_A((int)(255.0f * tok->glassEdgeAlpha * a)));
}
