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
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/icon.h"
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

/* Home 2.0 Bento layout: Continue Watching promoted to top-leading primary shelf (eliminates 20-card D-pad trap) */
void ds_clay_compute_bento2(float canvasW, float canvasH, float topY, float margin, float gap,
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

  Clay_ElementId idMain = CLAY_ID("DsB2Main");
  Clay_ElementId idHero = CLAY_ID("DsB2Hero");
  Clay_ElementId idHdr  = CLAY_ID("DsB2Hdr");
  Clay_ElementId idGrid = CLAY_ID("DsB2Grid");
  Clay_ElementId idSide = CLAY_ID("DsB2Side");
  Clay_ElementId idCw   = CLAY_ID("DsB2Cw");
  Clay_ElementId idFeat = CLAY_ID("DsB2Feat");

  CLAY(CLAY_ID("DsB2Root"), {
    .layout = {
      .sizing = { CLAY_SIZING_FIXED(canvasW), CLAY_SIZING_FIXED(canvasH) },
      .padding = { (uint16_t)margin, (uint16_t)margin, (uint16_t)topY, 40 },
      .childGap = (uint16_t)gap,
      .layoutDirection = CLAY_LEFT_TO_RIGHT,
    }
  }) {
    if (!rtl) {
      CLAY(idSide, {
        .layout = {
          .sizing = { CLAY_SIZING_FIXED(472), CLAY_SIZING_GROW(0) },
          .childGap = 20,
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idCw,   { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(456) } } }) {}
        CLAY(idFeat, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
      CLAY(idMain, {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
          .padding = { 24, 24, 24, 22 },
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idHero, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(466) } } }) {}
        CLAY(CLAY_ID("DsB2G1"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(20) } } }) {}
        CLAY(idHdr,  { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(36) } } }) {}
        CLAY(CLAY_ID("DsB2G2"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(8) } } }) {}
        CLAY(idGrid, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
    } else {
      CLAY(idMain, {
        .layout = {
          .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
          .padding = { 24, 24, 24, 22 },
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idHero, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(466) } } }) {}
        CLAY(CLAY_ID("DsB2G1R"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(20) } } }) {}
        CLAY(idHdr,  { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(36) } } }) {}
        CLAY(CLAY_ID("DsB2G2R"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(8) } } }) {}
        CLAY(idGrid, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
      CLAY(idSide, {
        .layout = {
          .sizing = { CLAY_SIZING_FIXED(472), CLAY_SIZING_GROW(0) },
          .childGap = 20,
          .layoutDirection = CLAY_TOP_TO_BOTTOM,
        }
      }) {
        CLAY(idCw,   { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(456) } } }) {}
        CLAY(idFeat, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } } }) {}
      }
    }
  }

  (void)Clay_EndLayout(0.016f);

  cache.mainPane    = clay_bbox_of(idMain);
  cache.hero        = clay_bbox_of(idHero);
  cache.shelfHeader = clay_bbox_of(idHdr);
  cache.shelfCards  = clay_bbox_of(idGrid);
  cache.side        = clay_bbox_of(idSide);
  cache.cwPanel     = clay_bbox_of(idCw);
  cache.featPanel   = clay_bbox_of(idFeat);

  lastW = canvasW; lastH = canvasH; lastTop = topY; lastM = margin; lastG = gap; lastRtl = rtl;
  cached = 1;
  *out = cache;
}

#ifndef SB_HOME_PREVIEW_ONLY
static uint32_t clay_rgba(Clay_Color c) {
  int r = (int)(c.r + 0.5f); if (r < 0) r = 0; if (r > 255) r = 255;
  int g = (int)(c.g + 0.5f); if (g < 0) g = 0; if (g > 255) g = 255;
  int b = (int)(c.b + 0.5f); if (b < 0) b = 0; if (b > 255) b = 255;
  int a = (int)(c.a + 0.5f); if (a < 0) a = 0; if (a > 255) a = 255;
  return RGBA(r, g, b, a);
}

/* Full Clay v0.14 -> GLES2 command dispatcher (rectangles, borders, text, images, scissors, custom Obsidian Frost panels) */
void ds_clay_render_cmds(const void *renderCmdArray) {
  if (!renderCmdArray) return;
  const Clay_RenderCommandArray *cmds = (const Clay_RenderCommandArray *)renderCmdArray;
  for (int32_t i = 0; i < cmds->length; i++) {
    Clay_RenderCommand *cmd = Clay_RenderCommandArray_Get((Clay_RenderCommandArray *)cmds, i);
    if (!cmd) continue;
    Clay_BoundingBox bb = cmd->boundingBox;
    switch (cmd->commandType) {
      case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
        uint32_t col = clay_rgba(cmd->renderData.rectangle.backgroundColor);
        float r = cmd->renderData.rectangle.cornerRadius.topLeft;
        gfx_rrect(bb.x, bb.y, bb.width, bb.height, r, col);
      } break;
      case CLAY_RENDER_COMMAND_TYPE_BORDER: {
        uint32_t col = clay_rgba(cmd->renderData.border.color);
        float r = cmd->renderData.border.cornerRadius.topLeft;
        float th = (float)cmd->renderData.border.width.top;
        if (th <= 0.0f) th = (float)cmd->renderData.border.width.left;
        if (th > 0.0f) gfx_ring(bb.x, bb.y, bb.width, bb.height, r, th, col);
      } break;
      case CLAY_RENDER_COMMAND_TYPE_TEXT: {
        Clay_StringSlice s = cmd->renderData.text.stringContents;
        if (!s.chars || s.length <= 0) break;
        char buf[512];
        int n = s.length < (int)sizeof(buf) - 1 ? s.length : (int)sizeof(buf) - 1;
        memcpy(buf, s.chars, (size_t)n); buf[n] = 0;
        int px = cmd->renderData.text.fontSize > 0 ? (int)cmd->renderData.text.fontSize : 18;
        int wt = cmd->renderData.text.fontId == 1 ? 700 : cmd->renderData.text.fontId == 2 ? 500 : 600;
        text_draw(buf, bb.x, bb.y, px, wt, clay_rgba(cmd->renderData.text.textColor),
                  (float)cmd->renderData.text.letterSpacing, bb.width + 2.0f, ALIGN_LEFT);
      } break;
      case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
        GLuint tex = (GLuint)(uintptr_t)cmd->renderData.image.imageData;
        if (tex) {
          uint32_t tint = clay_rgba(cmd->renderData.image.backgroundColor);
          if (!(tint >> 24)) tint = WHITE_A(255);
          gfx_image(tex, bb.x, bb.y, bb.width, bb.height, cmd->renderData.image.cornerRadius.topLeft, tint, 0, 0, 1, 1);
        }
      } break;
      case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
        gfx_clip_push(bb.x, bb.y, bb.width, bb.height);
        break;
      case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
        gfx_clip_pop();
        break;
      case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
        const DsClayCustom *cu = (const DsClayCustom *)cmd->renderData.custom.customData;
        if (!cu) break;
        if (cu->kind == DS_CLAY_FROST) ds_frost_panel(bb.x, bb.y, bb.width, bb.height, cu->radius, cu->focused);
        else if (cu->kind == DS_CLAY_SURFACE) ds_surface(bb.x, bb.y, bb.width, bb.height, cu->radius, cu->focused);
        else if (cu->kind == DS_CLAY_ICON && cu->icon && cu->icon[0]) icon_draw(cu->icon, bb.x, bb.y, bb.width < bb.height ? bb.width : bb.height, cu->color ? cu->color : DS_TEXT_1);
        else if (cu->kind == DS_CLAY_PROGRESS) ds_progress(bb.x, bb.y, bb.width, bb.height, cu->frac, cu->color);
      } break;
      default: break;
    }
  }
}
#endif
