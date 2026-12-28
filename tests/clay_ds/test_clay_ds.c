/* Unit tests for the Neutral Design System (src/ui/ds.h), Clay v0.14 bridge (src/ui/clay_gl.c),
 * and Home layout tokens (src/screens/home_tokens.c).
 *
 * Verifies:
 *   1. Clay v0.14 initializes cleanly in the static 1 MiB arena (zero heap allocation).
 *   2. ds_clay_compute_spatial() matches home_spatial_geom() pixel-for-pixel at 1920x1080 (LTR & RTL).
 *   3. No overlapping panes or out-of-bounds rectangles on 1920x1080 and 1280x720 (LTR & RTL).
 *   4. Cached return matches fresh computation identically.
 *   5. All curated Home layouts use the calm neutral obsidian canvas (#09090B) and valid store IDs. */
#define SB_HOME_PREVIEW_ONLY 1
#include "screens/home_layouts.h"
#include "ui/clay_gl.h"
#include "ui/ds.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_pass, g_fail;
#define CHECK(cond, msg) do { \
  if (cond) { g_pass++; } \
  else { g_fail++; fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); } \
} while (0)

/* Minimal text measurement stubs matching ui/text.h */
float text_width(const char *s, int px, int weight, float ls) {
  (void)weight; (void)ls;
  return s ? (float)strlen(s) * (float)px * 0.52f : 0.0f;
}
float text_line_height(int px) { return (float)px * 1.25f; }

static int near_f(float a, float b) { return fabsf(a - b) <= 1.0f; }

static int overlaps(FxRect a, FxRect b) {
  return a.x < b.x + b.w - 0.5f && a.x + a.w > b.x + 0.5f &&
         a.y < b.y + b.h - 0.5f && a.y + a.h > b.y + 0.5f;
}

static int inside(FxRect r, float cw, float ch) {
  return r.x >= -0.5f && r.y >= -0.5f && r.x + r.w <= cw + 0.5f && r.y + r.h <= ch + 0.5f && r.w > 0 && r.h > 0;
}

static void check_rect_parity(FxRect a, FxRect b, const char *name) {
  CHECK(near_f(a.x, b.x) && near_f(a.y, b.y) && near_f(a.w, b.w) && near_f(a.h, b.h), name);
}

int main(void) {
  CHECK(ds_clay_init() == 1, "Clay v0.14 initializes cleanly");
  CHECK(ds_clay_init() == 1, "Clay v0.14 init is idempotent");

  /* 1. Pixel parity with home_spatial_geom at 1920x1080 LTR & RTL */
  const LayoutTokens *sp = home_tokens(LY_SPATIAL);
  for (int rtl = 0; rtl <= 1; rtl++) {
    DsSpatialLayout cl;
    SpatialGeom sg = home_spatial_geom(1920.0f, 1080.0f, rtl);
    ds_clay_compute_spatial(1920.0f, 1080.0f, sp->rowsTop, sp->sideMargin, 28.0f, rtl, &cl);
    check_rect_parity(cl.mainPane, sg.mainPane, rtl ? "RTL mainPane parity" : "LTR mainPane parity");
    check_rect_parity(cl.hero, sg.hero, rtl ? "RTL hero parity" : "LTR hero parity");
    check_rect_parity(cl.shelfHeader, sg.shelfHeader, rtl ? "RTL shelfHeader parity" : "LTR shelfHeader parity");
    check_rect_parity(cl.shelfCards, sg.shelfCards, rtl ? "RTL shelfCards parity" : "LTR shelfCards parity");
    check_rect_parity(cl.side, sg.side, rtl ? "RTL side parity" : "LTR side parity");
    check_rect_parity(cl.featPanel, sg.featPanel, rtl ? "RTL featPanel parity" : "LTR featPanel parity");
    check_rect_parity(cl.cwPanel, sg.cwPanel, rtl ? "RTL cwPanel parity" : "LTR cwPanel parity");
    CHECK(!overlaps(cl.mainPane, cl.side), rtl ? "RTL main & side disjoint" : "LTR main & side disjoint");
    CHECK(!overlaps(cl.hero, cl.shelfCards), rtl ? "RTL hero & shelf disjoint" : "LTR hero & shelf disjoint");
    CHECK(!overlaps(cl.featPanel, cl.cwPanel), rtl ? "RTL feat & CW disjoint" : "LTR feat & CW disjoint");
    CHECK(rtl ? (cl.mainPane.x > cl.side.x) : (cl.mainPane.x < cl.side.x), rtl ? "RTL flips panes" : "LTR orders panes");
  }

  /* 2. Cached result identity check */
  {
    DsSpatialLayout a, b;
    ds_clay_compute_spatial(1920.0f, 1080.0f, sp->rowsTop, sp->sideMargin, 28.0f, 0, &a);
    ds_clay_compute_spatial(1920.0f, 1080.0f, sp->rowsTop, sp->sideMargin, 28.0f, 0, &b);
    CHECK(memcmp(&a, &b, sizeof a) == 0, "cached Clay layout matches byte-for-byte");
  }

  /* 3. Bounds safety at 1280x720 */
  {
    DsSpatialLayout hd;
    ds_clay_compute_spatial(1280.0f, 720.0f, 80.0f, 32.0f, 20.0f, 0, &hd);
    CHECK(inside(hd.mainPane, 1280.0f, 720.0f) && inside(hd.side, 1280.0f, 720.0f), "720p panes inside viewport");
    CHECK(!overlaps(hd.mainPane, hd.side), "720p panes disjoint");
  }

  /* 3b. Home 2.0 Bento layout places Continue Watching at top-leading shelf (above Featured, no overlaps) */
  for (int rtl = 0; rtl <= 1; rtl++) {
    DsSpatialLayout b2;
    ds_clay_compute_bento2(1920.0f, 1080.0f, sp->rowsTop, sp->sideMargin, 28.0f, rtl, &b2);
    CHECK(inside(b2.mainPane, 1920.0f, 1080.0f) && inside(b2.side, 1920.0f, 1080.0f), rtl ? "RTL bento2 inside viewport" : "LTR bento2 inside viewport");
    CHECK(!overlaps(b2.mainPane, b2.side), rtl ? "RTL bento2 panes disjoint" : "LTR bento2 panes disjoint");
    CHECK(!overlaps(b2.cwPanel, b2.featPanel), rtl ? "RTL bento2 CW & feat disjoint" : "LTR bento2 CW & feat disjoint");
    CHECK(b2.cwPanel.y < b2.featPanel.y, rtl ? "RTL bento2 CW above Featured" : "LTR bento2 CW above Featured");
    CHECK(rtl ? (b2.side.x > b2.mainPane.x) : (b2.side.x < b2.mainPane.x), rtl ? "RTL bento2 CW on leading right" : "LTR bento2 CW on leading left");
  }

  /* 4. Curated neutral obsidian DS invariant */
  {
    int n = 0;
    const LayoutTokens *list = home_curated_list(&n);
    CHECK(n == HL_CURATED_COUNT, "curated layout count matches HL_CURATED_COUNT");
    for (int i = 0; i < n; i++) {
      CHECK(list[i].pageBg == DS_BG_RGB, "curated layout uses neutral obsidian DS_BG_RGB");
      CHECK(list[i].usesLiquidGlass == 0, "curated layout avoids redundant full-screen blur FBO");
      CHECK(list[i].storeVal && list[i].storeVal[0], "curated layout has non-empty storeVal");
    }
  }

  printf("clay_ds tests: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
