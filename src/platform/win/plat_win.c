/* Native Windows x64 Desktop-first + Couch/Gamepad platform backend for Stremio Origin.
 * Features:
 *   - Per-Monitor HiDPI v2, Windows 10/11 dark titlebar, taskbar/Alt+Tab app icon
 *   - Persistent window geometry & maximized/fullscreen state (winGeom in state.json)
 *   - 60-360 Hz monitor refresh rate detection, unlocked 512 MB RAM / 1 GB disk caches
 *   - Windows sleep/display wake lock during playback (SetThreadExecutionState)
 *   - Native system cursors (Arrow / Hand / I-Beam) for desktop hover ergonomics
 *   - Seamless Desktop <-> Couch/Gamepad mode switching (F11 / Alt+Enter / Gamepad) */
#include "platform/plat.h"
#include "core/keys.h"
#include "core/applog.h"
#include "core/store.h"
#include <winsock2.h>
#include <windows.h>
#include <SDL2/SDL_syswm.h>
#include "stb_image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char assetDir[1024], dataDir[1024], devName[128], uiLoc[32];
static SDL_Window *gWin;
static int gFullscreen;
static int gCouchMode;
static int gCurKind = -1;
static SDL_Cursor *gCur[3];

int plat_is_fullscreen(void) { return gFullscreen; }

void plat_set_fullscreen(int on) {
  if (!gWin) return;
  on = !!on;
  if (gFullscreen == on) return;
  gFullscreen = on;
  SDL_SetWindowFullscreen(gWin, gFullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void plat_toggle_fullscreen(void) { plat_set_fullscreen(!gFullscreen); }

int plat_couch_mode(void) { return gCouchMode; }

void plat_set_couch_mode(int on) {
  on = !!on;
  if (gCouchMode == on) return;
  gCouchMode = on;
  if (on && !gFullscreen && !getenv("SB_HIDDEN")) plat_set_fullscreen(1);
}

void plat_set_cursor(int kind) {
  if (kind < 0 || kind > 2 || kind == gCurKind) return;
  if (!gCur[0]) {
    gCur[0] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    gCur[1] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    gCur[2] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_IBEAM);
  }
  if (gCur[kind]) {
    SDL_SetCursor(gCur[kind]);
    gCurKind = kind;
  }
}

void plat_keep_awake(int on) {
  if (on) SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
  else SetThreadExecutionState(ES_CONTINUOUS);
}

void plat_save_window_state(SDL_Window *w) {
  if (!w || getenv("SB_HIDDEN")) return;
  Uint32 fl = SDL_GetWindowFlags(w);
  int maxd = (fl & SDL_WINDOW_MAXIMIZED) ? 1 : 0;
  int full = (fl & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) ? 1 : 0;
  int x = 0, y = 0, ww = 1440, hh = 810;
  if (!maxd && !full) {
    SDL_GetWindowPosition(w, &x, &y);
    SDL_GetWindowSize(w, &ww, &hh);
  } else {
    const char *prev = store_get("winGeom", "");
    int px, py, pw, ph, pm, pf;
    if (sscanf(prev, "%d,%d,%d,%d,%d,%d", &px, &py, &pw, &ph, &pm, &pf) >= 4 && pw >= 640 && ph >= 360) {
      x = px; y = py; ww = pw; hh = ph;
    }
  }
  if (ww >= 640 && hh >= 360) {
    char buf[96];
    snprintf(buf, sizeof buf, "%d,%d,%d,%d,%d,%d", x, y, ww, hh, maxd, full);
    store_set("winGeom", buf);
  }
}

void plat_restore_window_state(SDL_Window *w) {
  if (!w || getenv("SB_WINDOW") || getenv("SB_HIDDEN") || getenv("SB_FULLSCREEN")) return;
  const char *s = store_get("winGeom", "");
  int x = 0, y = 0, ww = 0, hh = 0, maxd = 0, full = 0;
  if (sscanf(s, "%d,%d,%d,%d,%d,%d", &x, &y, &ww, &hh, &maxd, &full) >= 4 && ww >= 640 && hh >= 360 && ww <= 7680 && hh <= 4320) {
    SDL_SetWindowSize(w, ww, hh);
    if (x > -ww + 64 && y > -64 && x < 12000 && y < 6000) SDL_SetWindowPosition(w, x, y);
    if (full) plat_set_fullscreen(1);
    else if (maxd) SDL_MaximizeWindow(w);
  }
}

static void win_mkdir_p(const char *dir) {
  char tmp[1024];
  snprintf(tmp, sizeof tmp, "%s", dir);
  for (char *p = tmp + 1; *p; p++) {
    if (*p == '\\' || *p == '/') {
      if (p > tmp && p[-1] == ':') continue;
      char c = *p; *p = 0; CreateDirectoryA(tmp, NULL); *p = c;
    }
  }
  CreateDirectoryA(tmp, NULL);
}

void plat_pre_init(const char *appId) {
  (void)appId;
  sb_win_net_init();

  /* Per-Monitor HiDPI v2 awareness for razor-sharp 4K / 1440p Windows displays */
  HMODULE u32 = GetModuleHandleA("user32.dll");
  if (u32) {
    typedef BOOL (WINAPI *PFN_SetDpiCtx)(void *);
    PFN_SetDpiCtx fn = (PFN_SetDpiCtx)(void *)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
    if (fn) fn((void *)(intptr_t)-4); /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */
  }

  /* Locate assets: SB_ASSETS env -> <exe_dir>\assets -> .\assets */
  const char *a = getenv("SB_ASSETS");
  if (a && a[0]) {
    snprintf(assetDir, sizeof assetDir, "%s", a);
  } else {
    char exe[1024] = "";
    DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe - 1);
    if (n > 0) {
      char *sl = strrchr(exe, '\\');
      if (sl) *sl = 0;
      char cand[1100];
      snprintf(cand, sizeof cand, "%s\\assets", exe);
      DWORD attr = GetFileAttributesA(cand);
      if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        snprintf(assetDir, sizeof assetDir, "%s", cand);
      else
        snprintf(assetDir, sizeof assetDir, "assets");
    } else {
      snprintf(assetDir, sizeof assetDir, "assets");
    }
  }

  /* Data directory: %APPDATA%\StremioOrigin (or SB_DATADIR override) */
  const char *dd = getenv("SB_DATADIR");
  if (dd && dd[0]) {
    snprintf(dataDir, sizeof dataDir, "%s", dd);
  } else {
    const char *ad = getenv("APPDATA");
    if (!ad || !ad[0]) ad = getenv("LOCALAPPDATA");
    snprintf(dataDir, sizeof dataDir, "%s\\StremioOrigin", (ad && ad[0]) ? ad : ".");
  }
  win_mkdir_p(dataDir);
  applog_start(dataDir);

  /* Device label for logs & user-agent */
  SYSTEM_INFO si; GetSystemInfo(&si);
  MEMORYSTATUSEX ms; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
  snprintf(devName, sizeof devName, "Windows x64 (%u cores, %llu GB RAM)",
           (unsigned)si.dwNumberOfProcessors, (unsigned long long)(ms.ullTotalPhys >> 30));

  /* System UI locale (e.g. "hu-HU", "en-US") */
  WCHAR wloc[64] = { 0 };
  if (GetUserDefaultLocaleName(wloc, 64) > 0) {
    WideCharToMultiByte(CP_UTF8, 0, wloc, -1, uiLoc, (int)sizeof uiLoc, NULL, NULL);
  }
}

void plat_post_window(SDL_Window *w) {
  gWin = w;
  SDL_SetWindowTitle(w, "Stremio Origin");
  SDL_SetWindowMinimumSize(w, 960, 540);

  /* Set native taskbar / titlebar / Alt+Tab window icon from assets/icon.png */
  {
    char icPath[1100];
    snprintf(icPath, sizeof icPath, "%s\\icon.png", assetDir);
    int iw = 0, ih = 0, ic = 0;
    unsigned char *px = stbi_load(icPath, &iw, &ih, &ic, 4);
    if (px && iw > 0 && ih > 0) {
      SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(
        px, iw, ih, 32, iw * 4,
        0x000000ffu, 0x0000ff00u, 0x00ff0000u, 0xff000000u);
      if (surf) {
        SDL_SetWindowIcon(w, surf);
        SDL_FreeSurface(surf);
      }
      stbi_image_free(px);
    }
  }

  /* Enable native Windows 10/11 dark titlebar */
  SDL_SysWMinfo wm;
  SDL_VERSION(&wm.version);
  if (SDL_GetWindowWMInfo(w, &wm) && wm.subsystem == SDL_SYSWM_WINDOWS) {
    HMODULE dwm = LoadLibraryA("dwmapi.dll");
    if (dwm) {
      typedef HRESULT (WINAPI *PFN_DwmSetAttr)(HWND, DWORD, LPCVOID, DWORD);
      PFN_DwmSetAttr fn = (PFN_DwmSetAttr)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute");
      if (fn) {
        BOOL dark = TRUE;
        if (FAILED(fn(wm.info.win.window, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark)))
          fn(wm.info.win.window, 19, &dark, sizeof dark);
      }
      FreeLibrary(dwm);
    }
  }
  plat_restore_window_state(w);
  plat_set_cursor(0);
}

const char *plat_asset_dir(void) { return assetDir; }
const char *plat_data_dir(void) { return dataDir; }

void plat_window_size(int *w, int *h, Uint32 *flags) {
  const char *s = getenv("SB_WINDOW");
  int ww = 1440, hh = 810;
  if (s && sscanf(s, "%dx%d", &ww, &hh) == 2 && ww > 200 && hh > 120) {}
  *w = ww; *h = hh;
  *flags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE;
  if (getenv("SB_FULLSCREEN")) { *flags |= SDL_WINDOW_FULLSCREEN_DESKTOP; gFullscreen = 1; }
  if (getenv("SB_HIDDEN")) *flags |= SDL_WINDOW_HIDDEN;
}

int plat_map_key(const SDL_KeyboardEvent *e) {
  SDL_Keycode sym = e->keysym.sym;
  Uint16 mod = e->keysym.mod;
  if (sym == SDLK_F11 || (sym == SDLK_RETURN && (mod & KMOD_ALT))) {
    if (e->type == SDL_KEYDOWN && !e->repeat) plat_toggle_fullscreen();
    return K_NONE;
  }
  switch (sym) {
    case SDLK_LEFT:  return K_LEFT;
    case SDLK_RIGHT: return K_RIGHT;
    case SDLK_UP:    return K_UP;
    case SDLK_DOWN:  return K_DOWN;
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return K_OK;
    case SDLK_ESCAPE: return K_BACK;
    case SDLK_BACKSPACE: return SDL_IsTextInputActive() ? K_NONE : K_BACK;
    case SDLK_SPACE: return SDL_IsTextInputActive() ? K_NONE : K_PLAYPAUSE;
    case SDLK_AUDIOPLAY: return K_PLAYPAUSE;
    case SDLK_AUDIOSTOP: return K_STOP;
    case SDLK_AUDIONEXT: return K_FF;
    case SDLK_AUDIOPREV: return K_REW;
    case SDLK_PAGEUP:   return K_CH_UP;
    case SDLK_PAGEDOWN: return K_CH_DOWN;
    case SDLK_F1: return K_RED;
    case SDLK_F2: return K_GREEN;
    case SDLK_F3: return K_YELLOW;
    case SDLK_F4: return K_BLUE;
    case SDLK_F12: return K_INFO;
    default: return K_NONE;
  }
}

int plat_text_input(void) { return 1; }
const char *plat_device_name(void) { return devName; }
const char *plat_log_header(void) { return devName; }

void plat_thread_background(int nice) {
  (void)nice;
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
}

int plat_mem_total_mb(void) {
  MEMORYSTATUSEX ms; ms.dwLength = sizeof ms;
  if (GlobalMemoryStatusEx(&ms)) {
    unsigned long long mb = ms.ullTotalPhys >> 20;
    return mb > 65536ULL ? 65536 : (int)mb;
  }
  return 8192;
}

int plat_display_hz(void) {
  int idx = gWin ? SDL_GetWindowDisplayIndex(gWin) : 0;
  SDL_DisplayMode dm;
  if (idx >= 0 && SDL_GetCurrentDisplayMode(idx, &dm) == 0 && dm.refresh_rate >= 24 && dm.refresh_rate <= 360)
    return dm.refresh_rate;
  return 60;
}

int plat_panel_lines(void) {
  SDL_DisplayMode dm;
  int idx = gWin ? SDL_GetWindowDisplayIndex(gWin) : 0;
  if (idx >= 0 && SDL_GetDesktopDisplayMode(idx, &dm) == 0 && dm.h > 0) return dm.h;
  return 1080;
}

int plat_lifecycle(const SDL_Event *e) {
  if (e->type == SDL_APP_DIDENTERFOREGROUND) return 1;
  if (e->type == SDL_APP_DIDENTERBACKGROUND) return -1;
  if (e->type == SDL_WINDOWEVENT) {
    if (e->window.event == SDL_WINDOWEVENT_RESTORED) return 1;
    if (e->window.event == SDL_WINDOWEVENT_MINIMIZED) return -1;
  }
  return 0;
}

const char *plat_ui_locale(void) { return uiLoc[0] ? uiLoc : NULL; }

/* Legacy webOS Luna no-op stubs (retained only for untouched shared core callers) */
char *plat_luna_call(const char *uri, const char *payload, int timeoutMs) { (void)uri; (void)payload; (void)timeoutMs; return NULL; }
unsigned long plat_luna_subscribe(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
unsigned long plat_luna_subscribe_app(const char *uri, const char *payload, PlatLunaCb cb, void *ud) { (void)uri; (void)payload; (void)cb; (void)ud; return 0; }
int plat_luna_send_app(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }
void plat_luna_cancel(unsigned long handle) { (void)handle; }
void plat_luna_pump(void) {}
int plat_luna_send(const char *uri, const char *payload) { (void)uri; (void)payload; return 0; }

void plat_pointer_visible(int on) { SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE); }
int plat_pointer_can_hide(void) { return 1; }
int plat_has_color_keys(void) { return 0; } /* Desktop Windows: hide LG TV remote red/green dots on the top bar! */
