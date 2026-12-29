/* Centralized visual design tokens for all Home layouts.
 * Grounded in the neutral obsidian Design System (ui/ds.h): no purple fog,
 * calm matte surfaces, artwork-first cards, strict 8px rhythm. */
#include "screens/home_layouts.h"
#include "ui/ds.h"

static const LayoutTokens HOME_TOKENS[LY_COUNT] = {
  /* 0: Classic — Apple TV+ / Infuse full-bleed luminous hero + spacious 10-foot poster shelves */
  [LY_CLASSIC] = {
    .id = LY_CLASSIC, .name = "Classic", .storeVal = "0", .curated = 1,
    .rowsTop = 562.0f, .sideMargin = 48.0f, .cardGap = 28.0f,
    .posterW = 276.0f, .posterH = 414.0f, .wideW = 500.0f, .wideH = 281.0f, .roundD = 178.0f,
    .cardRadius = 16.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 34.0f, .titleGapTop = 14.0f, .titleGapBot = 18.0f, .rowGapAfter = 32.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 1020.0f, .heroMaxLogoW = 540.0f, .heroMaxLogoH = 102.0f,
    .heroDescPx = 27.0f, .heroDescLh = 37.0f,
    .scrimLeftW = 1080.0f, .scrimLeftAlpha = 0.86f,
    .scrimTopH = 148.0f, .scrimTopAlpha = 0.60f,
    .scrimBotY = 490.0f, .scrimBotAlpha = 0.94f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 115, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 1: Split — Full-canvas 40/60 frosted glass editorial left + cinema viewport right */
  [LY_CINEMA] = {
    .id = LY_CINEMA, .name = "Split", .storeVal = "1", .curated = 1,
    .rowsTop = 764.0f, .sideMargin = 48.0f, .cardGap = 20.0f,
    .posterW = 352.0f, .posterH = 198.0f, .wideW = 352.0f, .wideH = 198.0f, .roundD = 152.0f,
    .cardRadius = 16.0f, .heroRadius = 22.0f, .panelRadius = 26.0f,
    .titlePx = 31.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 48.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 0.0f, .heroMaxW = 674.0f, .heroMaxLogoW = 520.0f, .heroMaxLogoH = 114.0f,
    .heroDescPx = 26.0f, .heroDescLh = 36.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.86f,
    .scrimTopH = 148.0f, .scrimTopAlpha = 0.56f,
    .scrimBotY = 660.0f, .scrimBotAlpha = 0.82f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.50f, .glassEdgeAlpha = 0.20f, .glassSpecAlpha = 0.34f,
    .scaleMax = 115, .hasSubBelow = 0, .hasTop10 = 1, .usesLiquidGlass = 0,
  },
  /* 2: Unused slot (legacy Billboard removed; resolves to Classic) */
  [2] = { 0 },
  /* 3: Unfold — Legacy focus-expanding rows (kept for backwards compatibility) */
  [LY_UNFOLD] = {
    .id = LY_UNFOLD, .name = "Unfold", .storeVal = "3", .curated = 0,
    .rowsTop = 150.0f, .sideMargin = 48.0f, .cardGap = 16.0f,
    .posterW = 150.0f, .posterH = 225.0f, .wideW = 300.0f, .wideH = 169.0f, .roundD = 120.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 18.0f,
    .titlePx = 26.0f, .titleGapTop = 0.0f, .titleGapBot = 20.0f, .rowGapAfter = 66.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 470.0f, .heroMaxLogoW = 420.0f, .heroMaxLogoH = 90.0f,
    .heroDescPx = 24.0f, .heroDescLh = 32.0f,
    .scrimLeftW = 0.0f, .scrimLeftAlpha = 0.0f,
    .scrimTopH = 0.0f, .scrimTopAlpha = 0.0f,
    .scrimBotY = 0.0f, .scrimBotAlpha = 0.0f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 4: Spatial — Luminous 2-pane Frosted Glass Bento powered by Clay v0.14 */
  [LY_SPATIAL] = {
    .id = LY_SPATIAL, .name = "Spatial", .storeVal = "4", .curated = 1,
    .rowsTop = 104.0f, .sideMargin = 48.0f, .cardGap = 20.0f,
    .posterW = 302.0f, .posterH = 356.0f, .wideW = 302.0f, .wideH = 226.0f, .roundD = 148.0f,
    .cardRadius = 16.0f, .heroRadius = 20.0f, .panelRadius = 26.0f,
    .titlePx = 30.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 48.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 40.0f, .heroMaxW = 720.0f, .heroMaxLogoW = 480.0f, .heroMaxLogoH = 100.0f,
    .heroDescPx = 25.0f, .heroDescLh = 34.0f,
    .scrimLeftW = 1040.0f, .scrimLeftAlpha = 0.86f,
    .scrimTopH = 148.0f, .scrimTopAlpha = 0.54f,
    .scrimBotY = 390.0f, .scrimBotAlpha = 0.72f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.48f, .glassEdgeAlpha = 0.20f, .glassSpecAlpha = 0.34f,
    .scaleMax = 100, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 5: Compact — Luminous centered stage + floating frosted glass 7-up 2:3 dock */
  [LY_MARQUEE] = {
    .id = LY_MARQUEE, .name = "Compact", .storeVal = "5", .curated = 1,
    .rowsTop = 630.0f, .sideMargin = 96.0f, .cardGap = 24.0f,
    .posterW = 206.0f, .posterH = 309.0f, .wideW = 316.0f, .wideH = 190.0f, .roundD = 150.0f,
    .cardRadius = 15.0f, .heroRadius = 0.0f, .panelRadius = 28.0f,
    .titlePx = 31.0f, .titleGapTop = 10.0f, .titleGapBot = 14.0f, .rowGapAfter = 24.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 260.0f, .heroMaxW = 1060.0f, .heroMaxLogoW = 640.0f, .heroMaxLogoH = 122.0f,
    .heroDescPx = 26.0f, .heroDescLh = 36.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.86f,
    .scrimTopH = 156.0f, .scrimTopAlpha = 0.54f,
    .scrimBotY = 470.0f, .scrimBotAlpha = 0.72f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.48f, .glassEdgeAlpha = 0.20f, .glassSpecAlpha = 0.34f,
    .scaleMax = 115, .hasSubBelow = 0, .hasTop10 = 1, .usesLiquidGlass = 0,
  },
  /* 6: Editorial — MUBI / Criterion atmospheric Coverflow gallery with frosted track */
  [LY_GALLERY] = {
    .id = LY_GALLERY, .name = "Editorial", .storeVal = "6", .curated = 1,
    .rowsTop = 182.0f, .sideMargin = 56.0f, .cardGap = 28.0f,
    .posterW = 368.0f, .posterH = 552.0f, .wideW = 560.0f, .wideH = 315.0f, .roundD = 224.0f,
    .cardRadius = 18.0f, .heroRadius = 20.0f, .panelRadius = 26.0f,
    .titlePx = 32.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 24.0f,
    .subBandH = 190.0f, .rankGutter = 0.0f,
    .heroPadX = 340.0f, .heroMaxW = 1240.0f, .heroMaxLogoW = 520.0f, .heroMaxLogoH = 88.0f,
    .heroDescPx = 26.0f, .heroDescLh = 36.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.86f,
    .scrimTopH = 156.0f, .scrimTopAlpha = 0.54f,
    .scrimBotY = 580.0f, .scrimBotAlpha = 0.78f,
    .pageBg = DS_BG_RGB,
    .glassFillAlpha = 0.46f, .glassEdgeAlpha = 0.20f, .glassSpecAlpha = 0.34f,
    .scaleMax = 115, .hasSubBelow = 1, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
};

int home_layout_valid(int ly) {
  return ly == LY_CLASSIC || ly == LY_CINEMA || ly == LY_UNFOLD ||
         ly == LY_SPATIAL || ly == LY_MARQUEE || ly == LY_GALLERY;
}

/* Only Classic remains a traditional scrolling horizontal-shelf layout. */
int home_is_shelf_layout(int ly) {
  return ly == LY_CLASSIC;
}

const LayoutTokens *home_tokens(int ly) {
  if (!home_layout_valid(ly)) return &HOME_TOKENS[LY_CLASSIC];
  return &HOME_TOKENS[ly];
}

const LayoutTokens *home_curated_list(int *outCount) {
  static LayoutTokens filled[HL_CURATED_COUNT];
  static int init;
  if (!init) {
    static const int ORD[HL_CURATED_COUNT] = { LY_CLASSIC, LY_SPATIAL, LY_MARQUEE, LY_CINEMA, LY_GALLERY };
    for (int i = 0; i < HL_CURATED_COUNT; i++) filled[i] = HOME_TOKENS[ORD[i]];
    init = 1;
  }
  if (outCount) *outCount = HL_CURATED_COUNT;
  return filled;
}
