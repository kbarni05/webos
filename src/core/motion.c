/* The app's motion in one place: how long the tweens and timers really take. Settings › Display › Animations:
   Full (the app's own pace), Calm (slower and softer), Fast, or Off (everything in place at once). Read from the
   store as it changes, never per frame more than a serial check. */
#include "core/anim.h"
#include "core/store.h"
#include <string.h>

float motion_factor(void) {
  static unsigned seen = ~0u; static float f = 0.83f;
  unsigned s = store_serial();
  if (s != seen) {
    seen = s;
    const char *m = store_get("uiMotion", "full");
    f = !strcmp(m, "calm") ? 1.15f : !strcmp(m, "fast") ? 0.55f : !strcmp(m, "off") ? 0.0f : 0.83f;
  }
  return f;
}
