/* Stremio Origin Design System (DS) component implementations.
 * Pure, calm, matte GLES primitives — zero glass-soup or Dribbble glow spam. */
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/icon.h"
#include "ui/text.h"

void ds_surface(float x, float y, float w, float h, float r, int focused) {
  gfx_glass_panel(x, y, w, h, r, focused ? DS_SURFACE_HOVER : DS_SURFACE,
                  focused ? DS_FOCUS_RING : DS_HAIRLINE, focused ? 0.08f : 0.03f);
  if (focused) gfx_ring(x, y, w, h, r, 2.0f, DS_FOCUS_RING);
}

void ds_frost_panel(float x, float y, float w, float h, float r, int focused) {
  gfx_shadow(x, y + 10.0f, w, h, r, 32.0f, DS_SHADOW_SOFT);
  gfx_glass_panel(x, y, w, h, r, DS_FROST_TINT,
                  focused ? DS_FROST_RIM_FOCUS : DS_FROST_RIM, focused ? 0.16f : 0.10f);
}

void ds_focus_ring(float x, float y, float w, float h, float r, float thickness) {
  float t = thickness > 0.0f ? thickness : 2.5f;
  gfx_ring_out(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f, r + 3.0f, t, DS_FOCUS_RING);
}

void ds_divider(float x, float y, float w) {
  gfx_rect(x, y, w, 1.0f, DS_HAIRLINE);
}

void ds_progress(float x, float y, float w, float h, float frac, uint32_t fillColor) {
  if (w <= 2.0f) return;
  if (frac < 0.0f) frac = 0.0f;
  if (frac > 1.0f) frac = 1.0f;
  float r = h * 0.5f;
  gfx_rrect(x, y, w, h, r, WHITE_A(46));
  float fw = w * frac;
  if (fw >= 1.0f) {
    gfx_rrect(x, y, fw, h, r, (fillColor & 0x00ffffffu) ? (fillColor | 0xFF000000u) : DS_TEXT_1);
  }
}

float ds_button(float x, float y, float h, const char *label, const char *icon,
                int primary, int focused, int rtl) {
  float padX = 28.0f, ic = 22.0f, gap = icon && icon[0] ? 11.0f : 0.0f;
  int px = 24;
  float lw = label && label[0] ? text_width(label, px, primary ? 700 : 600, 0) : 0.0f;
  float w = padX * 2.0f + (icon && icon[0] ? ic + gap : 0.0f) + lw;
  float bx = rtl ? x - w : x;
  float r = h * 0.5f;
  uint32_t bg = primary ? WHITE_A(focused ? 255 : 240)
                        : (focused ? DS_SURFACE_ELEV : 0xCC18181Cu);
  uint32_t fg = primary ? 0xFF0C0C0Eu : DS_TEXT_1;
  gfx_rrect(bx, y, w, h, r, bg);
  if (!primary) gfx_ring(bx, y, w, h, r, focused ? 2.0f : 1.0f, focused ? DS_FOCUS_RING : DS_HAIRLINE_STRONG);
  else if (focused) ds_focus_ring(bx, y, w, h, r, 2.5f);
  float cy = y + h * 0.5f;
  float tx = rtl ? bx + w - padX : bx + padX;
  if (icon && icon[0]) {
    float ix = rtl ? tx - ic : tx;
    icon_draw(icon, ix, cy - ic * 0.5f, ic, fg);
    tx = rtl ? ix - gap : ix + ic + gap;
  }
  if (label && label[0]) {
    text_draw(label, tx, cy - text_line_height(px) * 0.5f, px, primary ? 700 : 600, fg, 0, 0,
              rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  }
  return w;
}

void ds_section_title(const char *text, float x, float y, float maxW, int align) {
  if (!text || !text[0]) return;
  text_draw(text, x, y, DS_T_SECTION, 600, DS_TEXT_1, -0.3f, maxW, align);
}

void ds_scrim_neutral_left(float w, float h, float maxAlpha, int rtl) {
  uint32_t base = DS_BG_RGB;
  uint32_t v0 = base | ((uint32_t)(255.0f * maxAlpha) << 24);
  if (!rtl) gfx_rrect_h(0, 0, w, h, 0, v0, base);
  else gfx_rrect_h(SB_W - w, 0, w, h, 0, base, v0);
}

void ds_scrim_neutral_top(float h, float maxAlpha) {
  uint32_t base = DS_BG_RGB;
  uint32_t v0 = base | ((uint32_t)(255.0f * maxAlpha) << 24);
  gfx_rrect_v(0, 0, SB_W, h, 0, v0, base);
}

void ds_scrim_neutral_bot(float y, float h, float maxAlpha) {
  uint32_t base = DS_BG_RGB;
  uint32_t v1 = base | ((uint32_t)(255.0f * maxAlpha) << 24);
  gfx_rrect_v(0, y, SB_W, h, 0, base, v1);
}
