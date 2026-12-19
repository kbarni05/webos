/* Centralized Home layout tokens and modular layout interface shared across
 * home_tokens.c, home_classic.c, home_spatial.c, home_marquee.c, home_cinema.c,
 * home_gallery.c, board.c, and the desktop layout preview tool. */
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
  float subBandH;        /* Extra band below cards (e.g. Gallery title + meta) */
  float rankGutter;      /* Leading gutter for ranked numerals (Marquee Top 10) */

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

/* Spatial Bento fixed geometry derived from LayoutTokens (shared by renderer & preview). */
typedef struct {
  FxRect root;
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
  g.side = fx_take_start(&work, 392.0f, 28.0f, rtl);
  g.main = work;

  FxRect sideWork = g.side;
  g.featPanel = fx_take_top(&sideWork, 388.0f, 22.0f);
  g.cwPanel = sideWork;
  g.featCardH = 144.0f;
  g.cwRowH = 78.0f;

  FxRect mainWork = g.main;
  g.hero = fx_take_top(&mainWork, 506.0f, 28.0f);
  g.shelfHeader = fx_take_top(&mainWork, 40.0f, 6.0f);
  g.shelfCards = mainWork;
  g.cardW = t->posterW;
  g.cardH = t->posterH;
  g.cardGap = t->cardGap;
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
  float alpha, titleA, metaA;
} HomeHeroData;

/* Modular veil renderers. */
void home_cinema_veils(float a);
void home_marquee_veils(float a);
void home_gallery_veils(float a);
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

/* Spatial real frosted liquid-glass panel primitive (reuses core/app.c lgF FBO). */
void home_spatial_glass_panel(float x, float y, float w, float h, float r, float a, int seed);
#endif

#endif
