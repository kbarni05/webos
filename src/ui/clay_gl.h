/* Clay v0.14 <-> GLES2 declarative layout engine bridge for Stremio Origin.
 * Zero per-frame heap allocation; uses a single static arena and measures text
 * via the app's HarfBuzz / FreeType / BiDi text engine. */
#ifndef SB_CLAY_GL_H
#define SB_CLAY_GL_H

#include "ui/flex.h"
#include <stdint.h>

/* Computed 2-pane Spatial Bento rectangles from a real Clay v0.14 flex pass. */
typedef struct {
  FxRect mainPane;
  FxRect hero;
  FxRect shelfHeader;
  FxRect shelfCards;
  FxRect side;
  FxRect featPanel;
  FxRect cwPanel;
} DsSpatialLayout;

/* Custom element payload for declarative Clay v0.14 GLES2 rendering */
typedef enum {
  DS_CLAY_NONE = 0,
  DS_CLAY_FROST,    /* Obsidian Frost panel */
  DS_CLAY_SURFACE,  /* Matte Obsidian card surface */
  DS_CLAY_ICON,     /* Vector icon by name */
  DS_CLAY_PROGRESS  /* Progress bar (frac 0..1) */
} DsClayCustomKind;

typedef struct {
  DsClayCustomKind kind;
  float radius;
  int focused;
  const char *icon;
  uint32_t color;
  float frac;
} DsClayCustom;

int  ds_clay_init(void);
void ds_clay_compute_spatial(float canvasW, float canvasH, float topY, float margin, float gap,
                             int rtl, DsSpatialLayout *out);
/* Home 2.0 Bento layout: Continue Watching promoted to top-leading primary shelf */
void ds_clay_compute_bento2(float canvasW, float canvasH, float topY, float margin, float gap,
                            int rtl, DsSpatialLayout *out);

#ifndef SB_HOME_PREVIEW_ONLY
struct Clay_RenderCommandArray;
void ds_clay_render_cmds(const void *renderCmdArray);
#endif

#endif
