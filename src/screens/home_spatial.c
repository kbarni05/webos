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

/* Real 3-pass Gaussian frosted backdrop + GLES Liquid Glass refraction, prism bounce & focus-reactive glint. */
void home_glass_panel_rx(float x, float y, float w, float h, float r, int glazeAlpha, float a,
                         float focusU, float focusK, int seed) {
  if (a <= 0.003f || w <= 0.5f || h <= 0.5f) return;
  float fk = clampf(focusK, 0.0f, 1.0f);
  float fu = clampf(focusU, 0.0f, 1.0f);
  float n = (float)seed;
  float tm = (float)app_now() * (1.0f + 0.11f * n) + 13.0f * n;
  float p = 2.39f * n;
  /* Organic wandering light spot blended toward the active focused item (focusU) */
  float autoU = 0.5f + 0.34f * (0.6f * sinf(tm * 0.25f + p) + 0.4f * sinf(tm * 0.41f + 1.8f + p));
  float autoV = 0.24f + 0.09f * sinf(tm * 0.31f + 0.9f + p);
  float su = autoU + (fu - autoU) * (0.72f * fk);
  float sv = autoV + (0.14f - autoV) * (0.55f * fk);
  float spotK = (0.55f + 0.45f * fk) * fminf(1.0f, 110.0f / fmaxf(h, 1.0f));
  float pull = fminf(fmaxf(h * 0.06f, 8.0f), 20.0f) * (1.0f + 0.22f * fk);

  gfx_opacity_push(a);
  gfx_shadow(x, y + 12.0f, w, h, r, 42.0f + 8.0f * fk, BLACK_A((int)(108 + 26 * fk)));
  GLuint gt = ui_solid_glass() ? 0 : app_detail_glass_tex();
  if (gt) {
    float u0 = clampf(x / SB_W, 0.0f, 1.0f), u1 = clampf((x + w) / SB_W, 0.0f, 1.0f);
    float v0 = clampf(1.0f - y / SB_H, 0.0f, 1.0f), v1 = clampf(1.0f - (y + h) / SB_H, 0.0f, 1.0f);
    /* Real GLES optical refraction bending the blurred backdrop near glass edges + moving light spot */
    gfx_liquid_spot(su, sv, spotK);
    gfx_liquid(gt, x, y, w, h, r, pull, 1.0f, u0, v0, u1, v1);
    /* Subtle readability glaze (slightly more translucent on focus so glass visibly wakes up) */
    int ga = glazeAlpha - (int)(16.0f * fk);
    if (ga < 64) ga = 64;
    gfx_rrect(x, y, w, h, r, RGBA(12, 13, 18, ga));
    /* Dynamic accent tint wash — reacts seamlessly to the title's own accent color */
    gfx_rrect(x, y, w, h, r, col_alpha(ACC | 0xff000000u, 0.045f + 0.055f * fk));
    /* Top optical specular sheen + warm bottom caustic bounce */
    gfx_rrect_v(x, y, w, h * 0.42f, r, WHITE_A((int)(32 + 20 * fk)), WHITE_A(0));
    gfx_rrect_v(x, y + h * 0.72f, w, h * 0.28f, r, RGBA(255, 232, 208, 0), RGBA(255, 232, 208, (int)(14 + 14 * fk)));
    /* Subtle cyan prism inner bounce + inner bevel shadow */
    gfx_ring(x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f, r > 1.5f ? r - 1.5f : 0.0f, 1.4f, BLACK_A((int)(24 + 12 * fk)));
    gfx_ring(x, y, w, h, r, fminf(h * 0.06f, 4.0f), RGBA(62, 180, 255, (int)(14 + 22 * fk)));
    /* Outer Fresnel glass rim + focus-reactive top glint sweeping along su */
    gfx_ring(x, y, w, h, r, 1.0f + 0.35f * fk, WHITE_A((int)(54 + 46 * fk)));
    lglass_light(su - 0.12f);
    lglass_rim(x, y, w, h, r, 0.08f, 0.26f + 0.28f * fk, 1);
    lglass_light(0.0f);
  } else {
    gfx_rrect(x, y, w, h, r, RGBA(15, 16, 21, 224));
    gfx_ring(x, y, w, h, r, 1.0f, WHITE_A((int)(46 + 40 * fk)));
  }
  if (r > 2.0f) {
    gfx_clip_push(x, y, w, r + 6.0f);
    gfx_ring(x, y, w, h, r, 1.2f, WHITE_A((int)(88 + 48 * fk)));
    gfx_clip_pop();
  }
  gfx_opacity_pop();
}

void home_glass_panel(float x, float y, float w, float h, float r, int glazeAlpha, float a) {
  home_glass_panel_rx(x, y, w, h, r, glazeAlpha, a, 0.5f, 0.0f, 0);
}

/* Reactive Liquid Glass 10-foot TV pill CTA (glossy accent lens primary + cyan-prism glass secondary). */
float home_cta_button(float x, float y, float h, const char *label, const char *icon, int primary, int focused, int rtl) {
  int px = h >= 52.0f ? 22 : 20;
  float ic = h >= 52.0f ? 22.0f : 19.0f;
  float padX = h >= 52.0f ? 26.0f : 23.0f;
  float gap = (icon && icon[0]) ? 10.0f : 0.0f;
  float lw = (label && label[0]) ? text_width(label, px, primary ? 700 : 600, 0) : 0.0f;
  float w = padX * 2.0f + ((icon && icon[0]) ? ic + gap : 0.0f) + lw;
  float bx = rtl ? x - w : x;
  float r = h * 0.5f;
  float tm = (float)app_now();
  float sweep = 0.5f + 0.45f * sinf(tm * 0.85f);
  if (primary) {
    gfx_shadow(bx, y + 6.0f, w, h, r, focused ? 28.0f : 20.0f, col_alpha(ACC | 0xff000000u, focused ? 0.50f : 0.28f));
    gfx_rrect_v(bx, y, w, h, r, col_alpha(ACC2 | 0xff000000u, focused ? 1.0f : 0.94f), col_alpha(ACC | 0xff000000u, focused ? 1.0f : 0.94f));
    /* Top optical specular arc inside primary lens pill */
    gfx_rrect_v(bx + 3.0f, y + 2.0f, w - 6.0f, h * 0.42f, r, WHITE_A(focused ? 84 : 52), WHITE_A(0));
    gfx_rrect_v(bx, y + h * 0.62f, w, h * 0.38f, r, BLACK_A(0), BLACK_A(30));
    if (focused) gfx_glare_at(bx, y, w, h, r, sweep, WHITE_A(92), sweep - 0.5f);
    gfx_ring(bx, y, w, h, r, focused ? 2.2f : 1.1f, focused ? WHITE_A(232) : WHITE_A(118));
  } else {
    gfx_shadow(bx, y + 4.0f, w, h, r, 16.0f, BLACK_A(focused ? 88 : 54));
    gfx_rrect(bx, y, w, h, r, focused ? WHITE_A(56) : WHITE_A(30));
    gfx_rrect_v(bx, y, w, h * 0.48f, r, WHITE_A(focused ? 58 : 34), WHITE_A(0));
    gfx_rrect_v(bx, y + h * 0.65f, w, h * 0.35f, r, RGBA(255, 232, 208, 0), RGBA(255, 232, 208, focused ? 28 : 14));
    gfx_ring(bx, y, w, h, r, 2.2f, RGBA(62, 180, 255, focused ? 52 : 22));
    if (focused) gfx_glare_at(bx, y, w, h, r, sweep, WHITE_A(76), sweep - 0.5f);
    gfx_ring(bx, y, w, h, r, focused ? 2.0f : 1.1f, focused ? DS_FOCUS_RING : WHITE_A(64));
  }
  float cy = y + h * 0.5f;
  uint32_t fg = primary ? ACC_FG : WHITE_A(250);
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
  /* Light obsidian wash so rich artwork glows straight through all 3 Liquid Glass Bento panels */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.38f * k));
  ds_scrim_neutral_top(148.0f, 0.48f * k);
}

void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed) {
  home_glass_panel_rx(x, y, w, h, r, 118, a, 0.5f, 0.2f, seed);
}
