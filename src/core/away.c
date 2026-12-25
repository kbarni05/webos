/* Windows window focus & minimized state (clean desktop multitasking: video keeps playing on
   another monitor or behind a browser, while minimizing pauses background trailers to save GPU). */
#include "core/away.h"
#include <stdio.h>

extern void app_back_in_front(void);
extern void btr_release(void);
extern void lpk_away(void);

static volatile int unfocused;
static int behind;

int app_focused(void) { return !unfocused; }
int app_behind(void) { return behind; }

void away_focus(int l) {
  if (l < 0) {
    unfocused = 1;
    if (!behind) {
      behind = 1;
      btr_release();
      lpk_away();
    }
  } else if (l > 0) {
    unfocused = 0;
    if (behind) {
      behind = 0;
      app_back_in_front();
    }
  }
}

void away_tick(void) {}
