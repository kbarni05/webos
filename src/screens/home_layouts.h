/* Centralized Home layout tokens and modular layout interface shared across
 * home_tokens.c, home_classic.c, home_spatial.c, home_marquee.c, home_cinema.c,
 * home_gallery.c, board.c, and the desktop layout preview tool.
 *
 * The 5 curated presets have deliberately distinct 1920x1080 silhouettes:
 *   LY_CLASSIC ("0"): Full-bleed left hero + horizontal poster shelves
 *   LY_SPATIAL ("4"): 2-pane Liquid Glass shell (main left + companion right)
 *   LY_MARQUEE ("5"): Spotlight — symmetrical centered stage + floating bottom dock
 *   LY_CINEMA  ("1"): Split — 41/59 dual-pane editorial + unobstructed art viewport
 *   LY_GALLERY ("6"): Showcase — kinetic Coverflow poster carousel + row pill tabs */
#ifndef SB_HOME_LAYOUTS_H
#define SB_HOME_LAYOUTS_H

#include <stdint.h>
#include "ui/flex.h"

/* Home's layout IDs stored in homeStyle (2 was dropped Billboard; 3 remains valid for legacy Unfold). */
enum {
  LY_CLASSIC = 0,
  LY_CINEMA  = 1,
  LY_UNFOLD  = 3,
  LY_SPATIAL = 4,
  LY_MARQUEE = 5,
  LY_GALLERY = 6,
  LY_COUNT   = 7
};

#define HL_CURATED_COUNT 5

typedef struct {
  int id;
  const char *name;      /* English key (localized via T(name)) */
  const char *storeVal;  /* Stored string in homeStyle */
  int curated;           /* 1 if displayed in Home Studio */

  float rowsTop;
  float sideMargin;
  float cardGap;

  float posterW, posterH;
  float wideW, wideH;
  float roundD;

  float cardRadius;
  float heroRadius;
  float panelRadius;

  float titlePx;
  float titleGapTop;
  float titleGapBot;
  float rowGapAfter;
  float subBandH;        /* Extra band below cards (optional metadata band) */
  float rankGutter;      /* Leading gutter for ranked numerals */

  float heroPadX;
  float heroMaxW;
  float heroMaxLogoW;
  float heroMaxLogoH;
  float heroDescPx;
  float heroDescLh;

  float scrimLeftW;
  float scrimLeftAlpha;
  float scrimTopH;
  float scrimTopAlpha;
  float scrimBotY;
  float scrimBotAlpha;

  uint32_t pageBg;       /* 0x00RRGGBB */
  float glassFillAlpha;
  float glassEdgeAlpha;
  float glassSpecAlpha;

  int scaleMax;
  int hasSubBelow;
  int hasTop10;
  int usesLiquidGlass;
} LayoutTokens;

/* Token lookup & curated list (implemented in home_tokens.c). */
const LayoutTokens *home_tokens(int ly);
const LayoutTokens *home_curated_list(int *outCount);
int home_layout_valid(int ly);
int home_is_shelf_layout(int ly);

/* ---- Spatial (LY_SPATIAL): 2-pane Liquid Glass shell (Main LEFT + Companion RIGHT, RTL-mirrored) ---- */
typedef struct {
  FxRect root;
  FxRect mainPane;
  FxRect side;
  FxRect featPanel;
  FxRect cwPanel;
  FxRect main;
  FxRect hero;
  FxRect shelfHeader;
  FxRect shelfCards;
  float featCardH;
  float cwRowH;
  float cardW, cardH, cardGap;
} SpatialGeom;

static inline SpatialGeom home_spatial_geom(float canvasW, float canvasH, int rtl) {
  const LayoutTokens *t = home_tokens(LY_SPATIAL);
  SpatialGeom g;
  g.root = fx_pad(fx_rect(0.0f, 0.0f, canvasW, canvasH), t->sideMargin, t->rowsTop, t->sideMargin, 44.0f);
  FxRect work = g.root;
  /* Reference-aligned balance: primary glass pane on leading side, companion pane on trailing side. */
  g.mainPane = fx_take_start(&work, 1318.0f, 28.0f, rtl);
  g.side = work;

  FxRect mainWork = fx_pad(g.mainPane, 24.0f, 24.0f, 24.0f, 22.0f);
  g.main = mainWork;
  g.hero = fx_take_top(&mainWork, 466.0f, 22.0f);
  g.shelfHeader = fx_take_top(&mainWork, 36.0f, 8.0f);
  g.shelfCards = mainWork;

  FxRect sideWork = g.side;
  g.featPanel = fx_take_top(&sideWork, 434.0f, 22.0f);
  g.cwPanel = sideWork;
  g.featCardH = 158.0f;
  g.cwRowH = 74.0f;

  g.cardW = t->posterW;
  g.cardH = t->posterH;
  g.cardGap = t->cardGap;
  return g;
}

/* ---- Spotlight (LY_MARQUEE): Symmetrical centered stage + floating bottom dock ---- */
typedef struct {
  FxRect stage;
  FxRect dock;
  FxRect header;
  FxRect cards;
  float cardW, cardH, cardGap;
  int visCount;
} SpotlightGeom;

static inline SpotlightGeom home_spotlight_geom(float canvasW, float canvasH) {
  const LayoutTokens *t = home_tokens(LY_MARQUEE);
  SpotlightGeom g;
  g.stage = fx_rect(260.0f, 114.0f, canvasW - 520.0f, t->rowsTop - 134.0f);
  float dockW = canvasW - t->sideMargin * 2.0f;
  float dockY = t->rowsTop;
  g.dock = fx_rect(t->sideMargin, dockY, dockW, canvasH - dockY - 34.0f);
  FxRect work = fx_pad(g.dock, 28.0f, 18.0f, 28.0f, 20.0f);
  g.header = fx_take_top(&work, 38.0f, 16.0f);
  g.cards = work;
  g.cardW = t->posterW;
  g.cardH = t->posterH;
  g.cardGap = t->cardGap;
  g.visCount = 7;
  return g;
}

/* ---- Split (LY_CINEMA): 41/59 dual-pane editorial left + unobstructed art viewport right ---- */
typedef struct {
  FxRect top;
  FxRect info;
  FxRect art;
  FxRect stripHeader;
  FxRect strip;
  float wideW, wideH, gap;
} SplitGeom;

static inline SplitGeom home_split_geom_at(float canvasW, float canvasH, float stripTopY, int rtl) {
  const LayoutTokens *t = home_tokens(LY_CINEMA);
  float topY = 108.0f;
  float minTopH = 440.0f;
  float maxStrip = stripTopY;
  if (maxStrip < topY + minTopH + 22.0f) maxStrip = topY + minTopH + 22.0f;
  SplitGeom g;
  g.top = fx_pad(fx_rect(0.0f, topY, canvasW, maxStrip - topY - 22.0f), t->sideMargin, 0.0f, t->sideMargin, 0.0f);
  FxRect work = g.top;
  g.info = fx_take_start(&work, 742.0f, 28.0f, rtl);
  g.art = work;

  FxRect bot = fx_pad(fx_rect(0.0f, maxStrip, canvasW, canvasH - maxStrip - 28.0f), t->sideMargin, 0.0f, t->sideMargin, 0.0f);
  g.stripHeader = fx_take_top(&bot, 38.0f, 12.0f);
  g.strip = bot;
  g.wideW = t->wideW;
  g.wideH = t->wideH;
  g.gap = t->cardGap;
  return g;
}

static inline SplitGeom home_split_geom(float canvasW, float canvasH, int rtl) {
  return home_split_geom_at(canvasW, canvasH, home_tokens(LY_CINEMA)->rowsTop, rtl);
}

/* ---- Showcase (LY_GALLERY): Kinetic Coverflow poster stage + row tabs + bottom caption ---- */
typedef struct {
  FxRect tabs;
  FxRect stage;
  FxRect caption;
  float centerW, centerH;
  float centerWideW, centerWideH;
  float centerY;
} ShowcaseGeom;

static inline ShowcaseGeom home_showcase_geom(float canvasW, float canvasH) {
  const LayoutTokens *t = home_tokens(LY_GALLERY);
  ShowcaseGeom g;
  g.tabs = fx_rect(t->sideMargin, 108.0f, canvasW - t->sideMargin * 2.0f, 48.0f);
  g.centerW = t->posterW;
  g.centerH = t->posterH;
  g.centerWideW = t->wideW;
  g.centerWideH = t->wideH;
  g.stage = fx_rect(0.0f, 182.0f, canvasW, g.centerH + 24.0f);
  g.centerY = g.stage.y + 8.0f;
  g.caption = fx_rect(340.0f, g.centerY + g.centerH + 28.0f, canvasW - 680.0f, canvasH - (g.centerY + g.centerH + 54.0f));
  return g;
}

#ifndef SB_HOME_PREVIEW_ONLY
#include "core/app.h"
#include "core/stremio.h"
#include "ui/widgets.h"
#include "ui/gl.h"

/* Host callbacks supplied by board.c so layout modules stay pure & decoupled. */
typedef struct {
  void *board;
  int (*play_pill)(void *board);
  float (*play_h)(int px);
  float (*play_line)(void *board, const Item *it, float x, float y, int px, float a, int al);
  float (*head_draw)(void *board, float x, float bot, float maxW, float maxH, int px, int n, float a);
  float (*chan_mark)(const void *view, float x, float y, float sc, int row, uint32_t under);
  float (*facts_draw)(void *board, const MetaParts *mp, float x, float y, int px, uint32_t c, float maxW, int ep);
  void (*progress_draw)(float x, float y, float w, float p, float a);
  void (*hero_pill_row)(void *board, const Item *it, float x, float y, int px, uint32_t bg, uint32_t fg, const char *secLabel, float a, int al);
  void (*hit_cta)(float x, float y, float w, float h, int btn);
  float (*rows_top)(void *board);
  float (*ci_base)(void);
  int (*logo_fit)(const char *u, float maxW, float maxH, float *w, float *h, GLuint *t);
  void (*ci_desc_fit)(const char *d, int *px, float *w, float *lh, int *n);
  void (*cl_desc_fit)(const char *d, float room, int *px, float *lh, int *n, const char **txt);
  float (*cl_desc_room)(void *board);
  void (*ep_tag)(const Item *it, char *out, size_t cap);
  const char *(*chan_cat)(const char *id, char *cb, size_t cap);
  const char *(*desc_fit_w)(const char *d, float w, int maxL, int px, int wt, int *nl);
} HomeHostOps;

typedef struct {
  const char *id, *type, *name, *metaLine, *castLine, *desc, *logo;
  const char *kick, *vEp, *vLeft;
  const Item *it;
  const MetaParts *mp;
  const MetaParts *mpL;
  int homeName;
  int wait;
  int ctaFocus; /* -1 none, 0 Play/Resume, 1 Details, 2 Library */
  float alpha, titleA, metaA;
} HomeHeroData;

/* Modular veil renderers. */
void home_cinema_veils(float a);
void home_marquee_veils(uint32_t themeCol, float a);
void home_gallery_veils(uint32_t themeCol, float a);
void home_spatial_veils(uint32_t themeCol, float a, float *outK);

/* Modular hero renderers. */
void home_classic_hero(const HomeHostOps *ops, const HomeHeroData *h, float yOffset);
void home_cinema_hero(const HomeHostOps *ops, const HomeHeroData *h);
void home_marquee_hero(const HomeHostOps *ops, const HomeHeroData *h);
void home_gallery_hero(const HomeHostOps *ops, const HomeHeroData *h);

/* Modular card / chrome helpers. */
void home_cinema_card_words(const HomeHostOps *ops, int shape, int idx, const Item *it, float x, float y, float w, float h);
void home_marquee_row_title(const char *title, int shape, float y, float gScale, int titlePx, int rtl);
void home_marquee_top10_num(int idx, float x, float y, float cw, float ch, uint32_t accent, int rtl);
void home_gallery_wide_card(const HomeHostOps *ops, const Item *it, const CardPrep *cp, float x, float y, float cw, float ch, int bold, uint32_t accent);
void home_gallery_poster_footer(const Item *it, float x, float y, float cw, float ch, int bold);

/* Shared reactive Liquid Glass panel & 10-foot TV pill CTA (reuses core/app.c 3-pass Gaussian lgF FBO). */
void  home_glass_panel_rx(float x, float y, float w, float h, float r, int glazeAlpha, float a,
                          float focusU, float focusK, int seed);
void  home_glass_panel(float x, float y, float w, float h, float r, int glazeAlpha, float a);
float home_cta_button(float x, float y, float h, const char *label, const char *icon, int primary, int focused, int rtl);
void  home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed);
#endif

#endif
