/* Lightweight zero-allocation C99 Flexbox/stack layout helpers (RTL-aware).
 * Every helper operates on value-type FxRect boxes so TV screens avoid
 * brittle hand-computed coordinates and duplicated LTR/RTL mirroring math. */
#ifndef SB_FLEX_H
#define SB_FLEX_H

#include <math.h>

typedef struct {
  float x, y, w, h;
} FxRect;

static inline FxRect fx_rect(float x, float y, float w, float h) {
  FxRect r = { x, y, w > 0.0f ? w : 0.0f, h > 0.0f ? h : 0.0f };
  return r;
}

static inline FxRect fx_pad(FxRect r, float left, float top, float right, float bot) {
  return fx_rect(r.x + left, r.y + top, r.w - left - right, r.h - top - bot);
}

static inline FxRect fx_inset(FxRect r, float p) {
  return fx_pad(r, p, p, p, p);
}

static inline FxRect fx_inset_xy(FxRect r, float px, float py) {
  return fx_pad(r, px, py, px, py);
}

/* Slice a fixed-height band off the top edge of *r, advancing *r downward. */
static inline FxRect fx_take_top(FxRect *r, float h, float gap) {
  float hh = h < r->h ? h : r->h;
  FxRect out = fx_rect(r->x, r->y, r->w, hh);
  float adv = hh + gap;
  r->y += adv;
  r->h = r->h > adv ? r->h - adv : 0.0f;
  return out;
}

/* Slice a fixed-height band off the bottom edge of *r, shrinking *r. */
static inline FxRect fx_take_bot(FxRect *r, float h, float gap) {
  float hh = h < r->h ? h : r->h;
  FxRect out = fx_rect(r->x, r->y + r->h - hh, r->w, hh);
  float adv = hh + gap;
  r->h = r->h > adv ? r->h - adv : 0.0f;
  return out;
}

/* Slice a fixed-width band off the leading edge (left in LTR, right in RTL). */
static inline FxRect fx_take_start(FxRect *r, float w, float gap, int rtl) {
  float ww = w < r->w ? w : r->w;
  float adv = ww + gap;
  FxRect out;
  if (rtl) {
    out = fx_rect(r->x + r->w - ww, r->y, ww, r->h);
  } else {
    out = fx_rect(r->x, r->y, ww, r->h);
    r->x += adv;
  }
  r->w = r->w > adv ? r->w - adv : 0.0f;
  return out;
}

/* Slice a fixed-width band off the trailing edge (right in LTR, left in RTL). */
static inline FxRect fx_take_end(FxRect *r, float w, float gap, int rtl) {
  float ww = w < r->w ? w : r->w;
  float adv = ww + gap;
  FxRect out;
  if (rtl) {
    out = fx_rect(r->x, r->y, ww, r->h);
    r->x += adv;
  } else {
    out = fx_rect(r->x + r->w - ww, r->y, ww, r->h);
  }
  r->w = r->w > adv ? r->w - adv : 0.0f;
  return out;
}

static inline void fx_split_h(FxRect r, float frac, float gap, int rtl, FxRect *first, FxRect *second) {
  float avail = r.w - gap;
  if (avail < 0.0f) avail = 0.0f;
  float w0 = avail * frac;
  FxRect work = r;
  if (first) *first = fx_take_start(&work, w0, gap, rtl);
  else (void)fx_take_start(&work, w0, gap, rtl);
  if (second) *second = work;
}

static inline void fx_split_v(FxRect r, float frac, float gap, FxRect *top, FxRect *bot) {
  float avail = r.h - gap;
  if (avail < 0.0f) avail = 0.0f;
  float h0 = avail * frac;
  FxRect work = r;
  if (top) *top = fx_take_top(&work, h0, gap);
  else (void)fx_take_top(&work, h0, gap);
  if (bot) *bot = work;
}

static inline FxRect fx_center(FxRect outer, float w, float h) {
  return fx_rect(outer.x + (outer.w - w) * 0.5f, outer.y + (outer.h - h) * 0.5f, w, h);
}

static inline FxRect fx_grid_cell(FxRect r, int col, int row, int cols, int rows, float gapX, float gapY, int rtl) {
  if (cols < 1) cols = 1;
  if (rows < 1) rows = 1;
  float cw = (r.w - gapX * (float)(cols - 1)) / (float)cols;
  float ch = (r.h - gapY * (float)(rows - 1)) / (float)rows;
  int mc = rtl ? (cols - 1 - col) : col;
  return fx_rect(r.x + mc * (cw + gapX), r.y + row * (ch + gapY), cw, ch);
}

/* Text anchor X coordinate inside a rect (0=left, 1=center, 2=right or start/end via rtl). */
static inline float fx_anchor_x(FxRect r, int rtl) {
  return rtl ? r.x + r.w : r.x;
}

static inline float fx_center_y(FxRect r, float lineH) {
  return r.y + (r.h - lineH) * 0.5f;
}

static inline float fx_mirror_x(float x, float w, float canvasW, int rtl) {
  return rtl ? canvasW - x - w : x;
}

#endif
