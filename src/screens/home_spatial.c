/* Spatial Home layout module — Calm matte 2-pane Bento powered by Clay v0.14.
 * Zero purple fog, zero nested glass-on-glass white outlines, pure matte surfaces. */
#include "screens/home_layouts.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/shared.h"

void home_spatial_veils(uint32_t themeCol, float a, float *outK) {
  (void)themeCol;
  if (a <= 0.003f) { if (outK) *outK = 0; return; }
  float k = a * (1.0f - 0.65f * btr_melt());
  if (outK) *outK = k;
  /* Pure calm obsidian wash — artwork inside the panes carries all color */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.90f * k));
  ds_scrim_neutral_top(148.0f, 0.68f * k);
}

/* Calm matte container surface — single 1px hairline, zero specular line spam. */
void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  (void)seed;
  gfx_rrect(x, y, w, h, r, col_alpha(DS_SURFACE, 0.96f * a));
  gfx_ring(x, y, w, h, r, 1.0f, col_alpha(DS_HAIRLINE, a));
}
