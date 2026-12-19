/* Centralized visual design tokens for all Home layouts.
 * Zero duplicated magic numbers across modules and desktop preview. */
#include "screens/home_layouts.h"

static const LayoutTokens HOME_TOKENS[LY_COUNT] = {
  /* 0: Classic — Refined editorial original */
  [LY_CLASSIC] = {
    .id = LY_CLASSIC, .name = "Classic", .storeVal = "0", .curated = 1,
    .rowsTop = 478.0f, .sideMargin = 48.0f, .cardGap = 28.0f,
    .posterW = 300.0f, .posterH = 450.0f, .wideW = 500.0f, .wideH = 281.0f, .roundD = 178.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 31.0f, .titleGapTop = 18.0f, .titleGapBot = 26.0f, .rowGapAfter = 34.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 998.4f, .heroMaxLogoW = 480.0f, .heroMaxLogoH = 96.0f,
    .heroDescPx = 27.0f, .heroDescLh = 40.5f,
    .scrimLeftW = 1120.0f, .scrimLeftAlpha = 0.90f,
    .scrimTopH = 180.0f, .scrimTopAlpha = 0.68f,
    .scrimBotY = 430.0f, .scrimBotAlpha = 1.0f,
    .pageBg = 0x0c0b11u,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 100, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 1: Cinema — Full-bleed widescreen editorial gallery */
  [LY_CINEMA] = {
    .id = LY_CINEMA, .name = "Cinema", .storeVal = "1", .curated = 1,
    .rowsTop = 786.0f, .sideMargin = 48.0f, .cardGap = 20.0f,
    .posterW = 336.0f, .posterH = 189.0f, .wideW = 336.0f, .wideH = 189.0f, .roundD = 150.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 30.0f, .titleGapTop = 0.0f, .titleGapBot = 22.0f, .rowGapAfter = 60.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 720.0f, .heroMaxLogoW = 620.0f, .heroMaxLogoH = 150.0f,
    .heroDescPx = 28.0f, .heroDescLh = 40.0f,
    .scrimLeftW = 1220.0f, .scrimLeftAlpha = 0.94f,
    .scrimTopH = 180.0f, .scrimTopAlpha = 0.72f,
    .scrimBotY = 390.0f, .scrimBotAlpha = 1.0f,
    .pageBg = 0x0c0b11u,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 0, .hasTop10 = 1, .usesLiquidGlass = 0,
  },
  /* 2: Unused slot (legacy Billboard removed; resolves to Classic) */
  [2] = { 0 },
  /* 3: Unfold — Legacy focus-expanding rows (kept for backwards compatibility) */
  [LY_UNFOLD] = {
    .id = LY_UNFOLD, .name = "Unfold", .storeVal = "3", .curated = 0,
    .rowsTop = 150.0f, .sideMargin = 48.0f, .cardGap = 16.0f,
    .posterW = 150.0f, .posterH = 225.0f, .wideW = 300.0f, .wideH = 169.0f, .roundD = 120.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 22.0f,
    .titlePx = 26.0f, .titleGapTop = 0.0f, .titleGapBot = 20.0f, .rowGapAfter = 66.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 470.0f, .heroMaxLogoW = 420.0f, .heroMaxLogoH = 90.0f,
    .heroDescPx = 24.0f, .heroDescLh = 32.0f,
    .scrimLeftW = 0.0f, .scrimLeftAlpha = 0.0f,
    .scrimTopH = 0.0f, .scrimTopAlpha = 0.0f,
    .scrimBotY = 0.0f, .scrimBotAlpha = 0.0f,
    .pageBg = 0x0e0f14u,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 4: Spatial — Modern frosted Liquid Glass Bento grid */
  [LY_SPATIAL] = {
    .id = LY_SPATIAL, .name = "Spatial", .storeVal = "4", .curated = 1,
    .rowsTop = 112.0f, .sideMargin = 48.0f, .cardGap = 24.0f,
    .posterW = 332.0f, .posterH = 326.0f, .wideW = 356.0f, .wideH = 200.0f, .roundD = 148.0f,
    .cardRadius = 26.0f, .heroRadius = 30.0f, .panelRadius = 30.0f,
    .titlePx = 26.0f, .titleGapTop = 0.0f, .titleGapBot = 20.0f, .rowGapAfter = 60.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 44.0f, .heroMaxW = 700.0f, .heroMaxLogoW = 430.0f, .heroMaxLogoH = 110.0f,
    .heroDescPx = 21.0f, .heroDescLh = 29.0f,
    .scrimLeftW = 1120.0f, .scrimLeftAlpha = 0.92f,
    .scrimTopH = 150.0f, .scrimTopAlpha = 0.57f,
    .scrimBotY = 430.0f, .scrimBotAlpha = 0.92f,
    .pageBg = 0x0e1018u,
    .glassFillAlpha = 0.54f, .glassEdgeAlpha = 0.22f, .glassSpecAlpha = 0.10f,
    .scaleMax = 100, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 1,
  },
  /* 5: Marquee — High-impact hero billboard with sleek shelves & Top 10 ranking */
  [LY_MARQUEE] = {
    .id = LY_MARQUEE, .name = "Marquee", .storeVal = "5", .curated = 1,
    .rowsTop = 518.0f, .sideMargin = 56.0f, .cardGap = 16.0f,
    .posterW = 232.0f, .posterH = 348.0f, .wideW = 416.0f, .wideH = 234.0f, .roundD = 156.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 28.0f, .titleGapTop = 14.0f, .titleGapBot = 18.0f, .rowGapAfter = 24.0f,
    .subBandH = 0.0f, .rankGutter = 92.0f,
    .heroPadX = 56.0f, .heroMaxW = 760.0f, .heroMaxLogoW = 540.0f, .heroMaxLogoH = 128.0f,
    .heroDescPx = 24.0f, .heroDescLh = 33.0f,
    .scrimLeftW = 1140.0f, .scrimLeftAlpha = 0.97f,
    .scrimTopH = 175.0f, .scrimTopAlpha = 0.74f,
    .scrimBotY = 410.0f, .scrimBotAlpha = 1.0f,
    .pageBg = 0x0a0a0eu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 0, .hasTop10 = 1, .usesLiquidGlass = 0,
  },
  /* 6: Gallery — Calm slate showcase with zero-overlay metadata underneath cards */
  [LY_GALLERY] = {
    .id = LY_GALLERY, .name = "Gallery", .storeVal = "6", .curated = 1,
    .rowsTop = 504.0f, .sideMargin = 56.0f, .cardGap = 22.0f,
    .posterW = 244.0f, .posterH = 366.0f, .wideW = 392.0f, .wideH = 220.0f, .roundD = 160.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 29.0f, .titleGapTop = 18.0f, .titleGapBot = 22.0f, .rowGapAfter = 32.0f,
    .subBandH = 58.0f, .rankGutter = 0.0f,
    .heroPadX = 56.0f, .heroMaxW = 760.0f, .heroMaxLogoW = 500.0f, .heroMaxLogoH = 122.0f,
    .heroDescPx = 23.0f, .heroDescLh = 32.0f,
    .scrimLeftW = 1160.0f, .scrimLeftAlpha = 0.95f,
    .scrimTopH = 175.0f, .scrimTopAlpha = 0.74f,
    .scrimBotY = 400.0f, .scrimBotAlpha = 1.0f,
    .pageBg = 0x0a0e16u,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 1, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
};

int home_layout_valid(int ly) {
  return ly == LY_CLASSIC || ly == LY_CINEMA || ly == LY_UNFOLD ||
         ly == LY_SPATIAL || ly == LY_MARQUEE || ly == LY_GALLERY;
}

int home_is_shelf_layout(int ly) {
  return ly == LY_CLASSIC || ly == LY_MARQUEE || ly == LY_GALLERY;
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
