/* Centralized visual design tokens for all Home layouts.
 * Grounded in the neutral obsidian Design System (ui/ds.h): no purple fog,
 * calm matte surfaces, artwork-first cards, strict 8px rhythm. */
#include "screens/home_layouts.h"

static const LayoutTokens HOME_TOKENS[LY_COUNT] = {
  /* 0: Classic — Apple TV / Infuse pure full-bleed hero + clean poster shelves */
  [LY_CLASSIC] = {
    .id = LY_CLASSIC, .name = "Classic", .storeVal = "0", .curated = 1,
    .rowsTop = 478.0f, .sideMargin = 48.0f, .cardGap = 28.0f,
    .posterW = 300.0f, .posterH = 450.0f, .wideW = 500.0f, .wideH = 281.0f, .roundD = 178.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 0.0f,
    .titlePx = 28.0f, .titleGapTop = 16.0f, .titleGapBot = 24.0f, .rowGapAfter = 32.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 48.0f, .heroMaxW = 998.4f, .heroMaxLogoW = 460.0f, .heroMaxLogoH = 92.0f,
    .heroDescPx = 24.0f, .heroDescLh = 35.0f,
    .scrimLeftW = 1160.0f, .scrimLeftAlpha = 0.92f,
    .scrimTopH = 168.0f, .scrimTopAlpha = 0.70f,
    .scrimBotY = 430.0f, .scrimBotAlpha = 1.0f,
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 100, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 1: Split — Full-canvas 40/60 editorial left + unobstructed artwork/trailer viewport right */
  [LY_CINEMA] = {
    .id = LY_CINEMA, .name = "Split", .storeVal = "1", .curated = 1,
    .rowsTop = 768.0f, .sideMargin = 48.0f, .cardGap = 20.0f,
    .posterW = 336.0f, .posterH = 189.0f, .wideW = 336.0f, .wideH = 189.0f, .roundD = 150.0f,
    .cardRadius = 14.0f, .heroRadius = 16.0f, .panelRadius = 16.0f,
    .titlePx = 26.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 48.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 0.0f, .heroMaxW = 680.0f, .heroMaxLogoW = 500.0f, .heroMaxLogoH = 112.0f,
    .heroDescPx = 22.0f, .heroDescLh = 32.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.94f,
    .scrimTopH = 156.0f, .scrimTopAlpha = 0.72f,
    .scrimBotY = 660.0f, .scrimBotAlpha = 0.98f,
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.10f, .glassSpecAlpha = 0.0f,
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
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.0f, .glassSpecAlpha = 0.0f,
    .scaleMax = 130, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 4: Spatial — Calm matte 2-pane Bento powered by Clay v0.14 (zero glass-soup) */
  [LY_SPATIAL] = {
    .id = LY_SPATIAL, .name = "Spatial", .storeVal = "4", .curated = 1,
    .rowsTop = 104.0f, .sideMargin = 48.0f, .cardGap = 20.0f,
    .posterW = 302.0f, .posterH = 356.0f, .wideW = 302.0f, .wideH = 226.0f, .roundD = 148.0f,
    .cardRadius = 14.0f, .heroRadius = 16.0f, .panelRadius = 18.0f,
    .titlePx = 24.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 48.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 40.0f, .heroMaxW = 680.0f, .heroMaxLogoW = 440.0f, .heroMaxLogoH = 92.0f,
    .heroDescPx = 20.0f, .heroDescLh = 28.0f,
    .scrimLeftW = 1040.0f, .scrimLeftAlpha = 0.92f,
    .scrimTopH = 148.0f, .scrimTopAlpha = 0.72f,
    .scrimBotY = 390.0f, .scrimBotAlpha = 0.96f,
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.92f, .glassEdgeAlpha = 0.09f, .glassSpecAlpha = 0.0f,
    .scaleMax = 100, .hasSubBelow = 0, .hasTop10 = 0, .usesLiquidGlass = 0,
  },
  /* 5: Compact — Plex / Jellyfin scannable 7-up 2:3 strip on neutral obsidian */
  [LY_MARQUEE] = {
    .id = LY_MARQUEE, .name = "Compact", .storeVal = "5", .curated = 1,
    .rowsTop = 636.0f, .sideMargin = 96.0f, .cardGap = 24.0f,
    .posterW = 206.0f, .posterH = 309.0f, .wideW = 316.0f, .wideH = 190.0f, .roundD = 150.0f,
    .cardRadius = 14.0f, .heroRadius = 0.0f, .panelRadius = 18.0f,
    .titlePx = 24.0f, .titleGapTop = 10.0f, .titleGapBot = 14.0f, .rowGapAfter = 24.0f,
    .subBandH = 0.0f, .rankGutter = 0.0f,
    .heroPadX = 260.0f, .heroMaxW = 980.0f, .heroMaxLogoW = 620.0f, .heroMaxLogoH = 124.0f,
    .heroDescPx = 22.0f, .heroDescLh = 32.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.92f,
    .scrimTopH = 176.0f, .scrimTopAlpha = 0.72f,
    .scrimBotY = 470.0f, .scrimBotAlpha = 0.98f,
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.09f, .glassSpecAlpha = 0.0f,
    .scaleMax = 115, .hasSubBelow = 0, .hasTop10 = 1, .usesLiquidGlass = 0,
  },
  /* 6: Editorial — MUBI / Criterion calm matte charcoal Coverflow gallery */
  [LY_GALLERY] = {
    .id = LY_GALLERY, .name = "Editorial", .storeVal = "6", .curated = 1,
    .rowsTop = 182.0f, .sideMargin = 56.0f, .cardGap = 28.0f,
    .posterW = 356.0f, .posterH = 534.0f, .wideW = 544.0f, .wideH = 306.0f, .roundD = 220.0f,
    .cardRadius = 14.0f, .heroRadius = 16.0f, .panelRadius = 18.0f,
    .titlePx = 26.0f, .titleGapTop = 0.0f, .titleGapBot = 16.0f, .rowGapAfter = 24.0f,
    .subBandH = 190.0f, .rankGutter = 0.0f,
    .heroPadX = 340.0f, .heroMaxW = 1240.0f, .heroMaxLogoW = 500.0f, .heroMaxLogoH = 84.0f,
    .heroDescPx = 21.0f, .heroDescLh = 30.0f,
    .scrimLeftW = 1920.0f, .scrimLeftAlpha = 0.94f,
    .scrimTopH = 176.0f, .scrimTopAlpha = 0.72f,
    .scrimBotY = 580.0f, .scrimBotAlpha = 0.98f,
    .pageBg = 0x09090bu,
    .glassFillAlpha = 0.0f, .glassEdgeAlpha = 0.09f, .glassSpecAlpha = 0.0f,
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
