/* Clay v0.14 <-> GLES2 declarative layout engine bridge for Stremio Origin.
 * Zero per-frame heap allocation; uses a single static arena and measures text
 * via the app's HarfBuzz / FreeType / BiDi text engine. */
#ifndef SB_CLAY_GL_H
#define SB_CLAY_GL_H

#include "ui/flex.h"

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

int  ds_clay_init(void);
void ds_clay_compute_spatial(float canvasW, float canvasH, float topY, float margin, float gap,
                             int rtl, DsSpatialLayout *out);

#endif
