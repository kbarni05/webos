/* Spatial Home layout module — Reactive Liquid Glass 2-pane Bento powered by Clay v0.14.
 * Also hosts the shared GPU-accelerated reactive Liquid Glass panel & pill CTA primitives
 * used across the Detail screen and all frosted Home presets (zero extra VRAM overhead). */
#include "screens/home_layouts.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/glass.h"
#include "ui/icon.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <math.h>

/* Clean 3-pass Gaussian frosted backdrop with quiet charcoal glaze and subtle hairline (zero prism/caustic gimmicks). */
void home_glass_panel_rx(float x, float y, float w, float h, float r, int glazeAlpha, float a,
                         float focusU, float focusK, int seed) {
  (void)focusU; (void)seed;
  if (a <= 0.003f || w <= 0.5f || h <= 0.5f) return;
  float fk = clampf(focusK, 0.0f, 1.0f);
  float pull = fminf(fmaxf(h * 0.03f, 5.0f), 12.0f);

  gfx_opacity_push(a);
  gfx_shadow(x, y + 12.0f, w, h, r, 38.0f, BLACK_A((int)(110 + 18 * fk)));
  GLuint gt = ui_solid_glass() ? 0 : app_detail_glass_tex();
  if (gt) {
    float u0 = clampf(x / SB_W, 0.0f, 1.0f), u1 = clampf((x + w) / SB_W, 0.0f, 1.0f);
    float v0 = clampf(1.0f - y / SB_H, 0.0f, 1.0f), v1 = clampf(1.0f - (y + h) / SB_H, 0.0f, 1.0f);
    gfx_liquid_spot(0.5f, 0.25f, 0.25f);
    gfx_liquid(gt, x, y, w, h, r, pull, 1.0f, u0, v0, u1, v1);
    int ga = glazeAlpha + 24;
    if (ga > 186) ga = 186;
    gfx_rrect(x, y, w, h, r, RGBA(10, 11, 14, ga));
    gfx_rrect_v(x, y, w, h * 0.28f, r, WHITE_A((int)(12 + 8 * fk)), WHITE_A(0));
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(26 + 22 * fk)));
    if (r > 0) { gfx_clip_push(x, y, w, r + 6.0f); gfx_ring(x, y, w, h, r, 1.2f, WHITE_A((int)(42 + 24 * fk))); gfx_clip_pop(); }
  } else {
    gfx_rrect(x, y, w, h, r, RGBA(13, 14, 18, 232));
    gfx_rrect_v(x, y, w, h * 0.24f, r, WHITE_A(10), WHITE_A(0));
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(26 + 22 * fk)));
  }
  gfx_opacity_pop();
}

void home_glass_panel(float x, float y, float w, float h, float r, int glazeAlpha, float a) {
  home_glass_panel_rx(x, y, w, h, r, glazeAlpha, a, 0.5f, 0.0f, 0);
}

/* Clean cinema 10-foot TV pill CTA (luminous alabaster primary, quiet charcoal secondary; icon-only renders as a crisp circle). */
float home_cta_button(float x, float y, float h, const char *label, const char *icon, int primary, int focused, int rtl) {
  int px = h >= 58.0f ? 25 : h >= 52.0f ? 23 : 21;
  float ic = h >= 58.0f ? 25.0f : h >= 52.0f ? 23.0f : 21.0f;
  float padX = h >= 58.0f ? 28.0f : h >= 52.0f ? 25.0f : 22.0f;
  int hasLbl = (label && label[0]);
  int hasIc = (icon && icon[0]);
  float gap = (hasIc && hasLbl) ? (h >= 58.0f ? 11.0f : 10.0f) : 0.0f;
  float lw = hasLbl ? text_width(label, px, primary ? 700 : 600, 0) : 0.0f;
  float w = (!hasLbl && hasIc) ? h : (padX * 2.0f + (hasIc ? ic + gap : 0.0f) + lw);
  float bx = rtl ? x - w : x;
  float r = h * 0.5f;
  if (primary) {
    gfx_shadow(bx, y + 6.0f, w, h, r, focused ? 26.0f : 16.0f, BLACK_A(focused ? 132 : 88));
    gfx_rrect(bx, y, w, h, r, focused ? WHITE_A(255) : RGBA(234, 235, 240, 248));
    if (focused) gfx_ring_out(bx - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, r + 3.0f, 2.4f, WHITE_A(222));
  } else {
    gfx_shadow(bx, y + 4.0f, w, h, r, focused ? 22.0f : 14.0f, BLACK_A(focused ? 108 : 56));
    gfx_rrect(bx, y, w, h, r, focused ? WHITE_A(250) : RGBA(16, 17, 22, 204));
    if (!focused) {
      gfx_rrect_v(bx, y, w, h * 0.50f, r, WHITE_A(12), WHITE_A(0));
      gfx_ring(bx, y, w, h, r, 1.0f, WHITE_A(44));
    } else {
      gfx_ring_out(bx - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, r + 3.0f, 2.2f, WHITE_A(205));
    }
  }
  float cy = y + h * 0.5f;
  uint32_t fg = (primary || focused) ? RGB(10, 10, 14) : WHITE_A(242);
  if (!hasLbl && hasIc) {
    icon_draw(icon, bx + (w - ic) * 0.5f, cy - ic * 0.5f, ic, fg);
    return w;
  }
  float tx = rtl ? bx + w - padX : bx + padX;
  if (hasIc) {
    float ix = rtl ? tx - ic : tx;
    icon_draw(icon, ix, cy - ic * 0.5f, ic, fg);
    tx = rtl ? ix - gap : ix + ic + gap;
  }
  if (hasLbl) {
    text_draw(label, tx, cy - text_line_height(px) * 0.5f, px, (primary || focused) ? 700 : 600, fg, 0, 0, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  }
  return w;
}

void home_spatial_veils(uint32_t themeCol, float a, float *outK) {
  (void)themeCol;
  if (a <= 0.003f) { if (outK) *outK = 0; return; }
  float k = a * (1.0f - 0.65f * btr_melt());
  if (outK) *outK = k;
  /* Light obsidian wash so rich artwork glows straight through all 3 Liquid Glass Bento panels */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.38f * k));
  ds_scrim_neutral_top(148.0f, 0.48f * k);
}

void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  home_glass_panel_rx(x, y, w, h, r, 118, a, 0.5f, 0.2f, seed);
}
