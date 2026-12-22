/* Clay v0.14 implementation & GLES bridge.
 * CLAY_DISABLE_SIMD keeps the binary cleanly portable across ARMv7 webOS and x86_64 hosts. */
#define CLAY_DISABLE_SIMD 1
#define CLAY_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "../../third_party/clay.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "ui/clay_gl.h"
#include "ui/gfx.h"
#include "ui/text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DS_CLAY_MAX_ELEMENTS 256
#define DS_CLAY_ARENA_BYTES (512 * 1024) /* 512 KiB static arena: TV-friendly, zero per-frame malloc */
static unsigned char g_clay_mem[DS_CLAY_ARENA_BYTES];
static int g_clay_ready = 0;

static void ds_clay_error(Clay_ErrorData err) {
  fprintf(stderr, "[clay] %.*s\n", (int)err.errorText.length, err.errorText.chars ? err.errorText.chars : "");
}

static Clay_Dimensions ds_clay_measure_text(Clay_StringSlice text, Clay_TextElementConfig *cfg, void *ud) {
  (void)ud;
  Clay_Dimensions d = { 0, 0 };
  if (!text.chars || text.length <= 0 || !cfg) return d;
  char buf[512];
  int n = text.length < (int)sizeof(buf) - 1 ? text.length : (int)sizeof(buf) - 1;
  memcpy(buf, text.chars, (size_t)n);
  buf[n] = 0;
  int px = cfg->fontSize > 0 ? (int)cfg->fontSize : 18;
  d.width = text_width(buf, px, 600, (float)cfg->letterSpacing);
  d.height = (float)(cfg->lineHeight > 0 ? cfg->lineHeight : text_line_height(px));
  return d;
}

int ds_clay_init(void) {
  if (g_clay_ready) return 1;
  Clay_SetMaxElementCount(DS_CLAY_MAX_ELEMENTS);
  Clay_SetMaxMeasureTextCacheWordCount(DS_CLAY_MAX_ELEMENTS * 2);
  uint32_t minMem = Clay_MinMemorySize();
  if (minMem > DS_CLAY_ARENA_BYTES) {
    fprintf(stderr, "[clay] arena too small: need %u bytes\n", (unsigned)minMem);
    return 0;
  }
  Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(sizeof(g_clay_mem), g_clay_mem);
  Clay_ErrorHandler eh = { ds_clay_error, NULL };
  Clay_Initialize(arena, (Clay_Dimensions){ SB_W, SB_H }, eh);
  Clay_SetMeasureTextFunction(ds_clay_measure_text, NULL);
  g_clay_ready = 1;
  return 1;
}

static FxRect clay_bbox_of(Clay_ElementId id) {
  Clay_ElementData data = Clay_GetElementData(id);
  if (!data.found) return (FxRect){ 0, 0, 0, 0 };
  return (FxRect){ data.boundingBox.x, data.boundingBox.y, data.boundingBox.width, data.boundingBox.height };
}

/* Declarative Clay v0.14 flexbox computation for the calm 2-pane Spatial layout. */
void ds_clay_compute_spatial(float canvasW, float canvasH, float topY, float margin, float gap,
                             int rtl, DsSpatialLayout *out) {
  if (!out) return;
  memset(out, 0, sizeof *out);
  if (!ds_clay_init()) return;

  static float lastW, lastH, lastTop, lastM, lastG;
  static int lastRtl = -1, cached = 0;
  static DsSpatialLayout cache;
  if (cached && lastW == canvasW && lastH == canvasH && lastTop == topY &&
      lastM == margin && lastG == gap && lastRtl == rtl) {
    *out = cache;
    return;
  }

  Clay_SetLayoutDimensions((Clay_Dimensions){ canvasW, canvasH });
  Clay_BeginLayout();

  Clay_ElementId idMain = CLAY_ID("DsSpMain");
  Clay_ElementId idHero = CLAY_ID("DsSpHero");
  Clay_ElementId idHdr  = CLAY_ID("DsSpHdr");
  Clay_ElementId idGrid = CLAY_ID("DsSpGrid");
  Clay_ElementId idSide = CLAY_ID("DsSpSide");
  Clay_ElementId idFeat = CLAY_ID("DsSpFeat");
  Clay_ElementId idCw   = CLAY_ID("DsSpCw");

  CLAY(CLAY_ID("DsSpRoot"), {
    .layout = {
      .sizing = { CLAY_SIZING_FIXED(canvasW), CLAY_SIZING_FIXED(canvasH) },
      .padding = { (uint16_t)margin, (uint16_t)margin, (uint16_t)topY, 44 },
      .childGap = (uint16_t)gap,
      .layoutDirection = CLAY_LEFT_TO_RIGHT,
    }
  }) {
    if (!rtl) {
      CLAY(idMain, {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
          .padding = { 24, 24, 24, 22 },
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idHero, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(466) } } }) {}
        CLAY(CLAY_ID("DsSpGap1"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(22) } } }) {}
        CLAY(idHdr,  { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(36) } } }) {}
        CLAY(CLAY_ID("DsSpGap2"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(8) } } }) {}
        CLAY(idGrid, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
      CLAY(idSide, {
        .layout = {
          .sizing = { CLAY_SIZING_FIXED(478), CLAY_SIZING_GROW(0) },
          .childGap = 22,
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idFeat, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(434) } } }) {}
        CLAY(idCw,   { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
    } else {
      CLAY(idSide, {
        .layout = {
          .sizing = { CLAY_SIZING_FIXED(478), CLAY_SIZING_GROW(0) },
          .childGap = 22,
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idFeat, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(434) } } }) {}
        CLAY(idCw,   { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
      CLAY(idMain, {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
          .padding = { 24, 24, 24, 22 },
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idHero, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(466) } } }) {}
        CLAY(CLAY_ID("DsSpGap1R"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(22) } } }) {}
        CLAY(idHdr,  { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(36) } } }) {}
        CLAY(CLAY_ID("DsSpGap2R"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(8) } } }) {}
        CLAY(idGrid, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
    }
  }

  (void)Clay_EndLayout(0.016f);

  cache.mainPane    = clay_bbox_of(idMain);
  cache.hero        = clay_bbox_of(idHero);
  cache.shelfHeader = clay_bbox_of(idHdr);
  cache.shelfCards  = clay_bbox_of(idGrid);
  cache.side        = clay_bbox_of(idSide);
  cache.featPanel   = clay_bbox_of(idFeat);
  cache.cwPanel     = clay_bbox_of(idCw);

  lastW = canvasW; lastH = canvasH; lastTop = topY; lastM = margin; lastG = gap; lastRtl = rtl;
  cached = 1;
  *out = cache;
}
