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

/* Calm matte-frosted cinema surface: soft 3-pass Gaussian blur for depth, neutral obsidian glaze,
 * whisper hairline rim and subtle focus lift — zero distracting cyan/orange glow or wandering blobs. */
void home_glass_panel_rx(float x, float y, float w, float h, float r, int glazeAlpha, float a,
                         float focusU, float focusK, int seed) {
  (void)focusU; (void)seed;
  if (a <= 0.003f || w <= 0.5f || h <= 0.5f) return;
  float fk = clampf(focusK, 0.0f, 1.0f);
  int ga = glazeAlpha;
  if (ga < 152) ga = 152;
  ga -= (int)(12.0f * fk);
  if (ga < 136) ga = 136;

  gfx_opacity_push(a);
  gfx_shadow(x, y + 12.0f, w, h, r, 38.0f + 6.0f * fk, BLACK_A((int)(96 + 20 * fk)));
  GLuint gt = ui_solid_glass() ? 0 : app_detail_glass_tex();
  if (gt) {
    float u0 = clampf(x / SB_W, 0.0f, 1.0f), u1 = clampf((x + w) / SB_W, 0.0f, 1.0f);
    float v0 = clampf(1.0f - y / SB_H, 0.0f, 1.0f), v1 = clampf(1.0f - (y + h) / SB_H, 0.0f, 1.0f);
    /* Direct pixel-aligned 3-pass Gaussian blur (no FS_LIQUID pill distortion, cyan stripe, or oversaturation) */
    gfx_image(gt, x, y, w, h, r, WHITE_A(255), u0, v0, u1, v1);
    /* Restrained neutral obsidian glaze for crisp 10-foot TV legibility */
    gfx_rrect(x, y, w, h, r, RGBA(11, 12, 16, ga));
    /* Ultra-subtle top vertical sheen (Apple TV+ matte glass restraint) */
    gfx_rrect_v(x, y, w, h * 0.28f, r, WHITE_A((int)(14 + 8 * fk)), WHITE_A(0));
    /* Single crisp hairline rim (brightens softly when focused) */
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(34 + 26 * fk)));
  } else {
    gfx_rrect(x, y, w, h, r, DS_FROST_TINT_SOLID);
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(34 + 24 * fk)));
  }
  if (r > 2.0f) {
    gfx_clip_push(x, y, w, r + 4.0f);
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(32 + 18 * fk)));
    gfx_clip_pop();
  }
  gfx_opacity_pop();
}

void home_glass_panel(float x, float y, float w, float h, float r, int glazeAlpha, float a) {
  home_glass_panel_rx(x, y, w, h, r, glazeAlpha, a, 0.5f, 0.0f, 0);
}

/* Calm tactile 10-foot TV pill CTA (matte accent primary + quiet frosted secondary, zero laser glare). */
float home_cta_button(float x, float y, float h, const char *label, const char *icon, int primary, int focused, int rtl) {
  int px = h >= 52.0f ? 22 : 20;
  float ic = h >= 52.0f ? 22.0f : 19.0f;
  float padX = h >= 52.0f ? 26.0f : 23.0f;
  float gap = (icon && icon[0]) ? 10.0f : 0.0f;
  float lw = (label && label[0]) ? text_width(label, px, primary ? 700 : 600, 0) : 0.0f;
  float w = padX * 2.0f + ((icon && icon[0]) ? ic + gap : 0.0f) + lw;
  float bx = rtl ? x - w : x;
  float r = h * 0.5f;
  if (primary) {
    gfx_shadow(bx, y + 6.0f, w, h, r, focused ? 22.0f : 14.0f, BLACK_A(focused ? 100 : 64));
    gfx_rrect_v(bx, y, w, h, r, col_alpha(ACC2 | 0xff000000u, focused ? 1.0f : 0.96f), col_alpha(ACC | 0xff000000u, focused ? 1.0f : 0.96f));
    gfx_rrect_v(bx + 2.0f, y + 1.0f, w - 4.0f, h * 0.36f, r, WHITE_A(focused ? 36 : 22), WHITE_A(0));
    gfx_ring(bx, y, w, h, r, focused ? 2.2f : 1.0f, focused ? DS_FOCUS_RING : WHITE_A(56));
  } else {
    gfx_shadow(bx, y + 4.0f, w, h, r, 14.0f, BLACK_A(focused ? 76 : 44));
    gfx_rrect(bx, y, w, h, r, focused ? WHITE_A(46) : WHITE_A(24));
    gfx_ring(bx, y, w, h, r, focused ? 2.0f : 1.0f, focused ? DS_FOCUS_RING : WHITE_A(44));
  }
  float cy = y + h * 0.5f;
  uint32_t fg = primary ? ACC_FG : WHITE_A(246);
  float tx = rtl ? bx + w - padX : bx + padX;
  if (icon && icon[0]) {
    float ix = rtl ? tx - ic : tx;
    icon_draw(icon, ix, cy - ic * 0.5f, ic, fg);
    tx = rtl ? ix - gap : ix + ic + gap;
  }
  if (label && label[0]) {
    text_draw(label, tx, cy - text_line_height(px) * 0.5f, px, primary ? 700 : 600, fg, 0, 0, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  }
  return w;
}

void home_spatial_veils(uint32_t themeCol, float a, float *outK) {
  (void)themeCol;
  if (a <= 0.003f) { if (outK) *outK = 0; return; }
  float k = a * (1.0f - 0.65f * btr_melt());
  if (outK) *outK = k;
  /* Calm neutral obsidian wash anchoring the matte-frosted Bento panes */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.48f * k));
  ds_scrim_neutral_top(148.0f, 0.54f * k);
}

void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  home_glass_panel_rx(x, y, w, h, r, 162, a, 0.5f, 0.0f, seed);
}
