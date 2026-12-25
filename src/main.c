/* Stremio Origin for Windows — Native C/OpenGL/libmpv Desktop + Couch/Gamepad Edition.
 * Clean Windows-only main loop: 60-360 Hz adaptive VSync, Per-Monitor HiDPI,
 * hardware-accelerated libmpv video FBO, Drag & Drop media/subtitles, native clipboard,
 * right-click context menus, desktop keyboard shortcuts, and hot-plug Xbox/PlayStation gamepads. */
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <sys/stat.h>

#include "platform/win/gl_win.h"
#include "platform/plat.h"
#include "platform/mem.h"
#include "core/applog.h"
#include "core/away.h"
#include "core/castlink.h"
#include "core/crashrep.h"
#include "core/i18n.h"
#include "core/keys.h"
#include "core/live.h"
#include "core/net.h"
#include "core/p2p.h"
#include "core/pace.h"
#include "core/store.h"
#include "core/stremio.h"
#include "core/stress.h"
#include "core/video.h"
#include "core/app.h"
#include "ui/asssubs.h"
#include "ui/gfx.h"
#include "ui/icon.h"
#include "ui/img.h"
#include "ui/nerds.h"
#include "ui/sound.h"
#include "ui/text.h"
#include "screens/aipick.h"
#include "screens/board.h"
#include "screens/cwmenu.h"
#include "screens/detail.h"
#include "screens/login.h"
#include "screens/player.h"
#include "screens/search.h"
#include "screens/settings.h"
#include "screens/similar.h"
#include "screens/splash.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#ifndef SB_APP_ID
#define SB_APP_ID "tv.stremioorigin.app"
#endif

static int vsyncOn;

static void screenshot(const char *path, int w, int h) {
  unsigned char *px = malloc((size_t)w * h * 4), *flip = malloc((size_t)w * h * 4);
  if (!px || !flip) { free(px); free(flip); return; }
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
  for (int y = 0; y < h; y++) memcpy(flip + (size_t)y * w * 4, px + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4);
  for (size_t i = 3; i < (size_t)w * h * 4; i += 4) flip[i] = 255;
  stbi_write_png(path, w, h, 4, flip, w * 4);
  free(px); free(flip);
  fprintf(stderr, "[shot] %s\n", path);
}

/* ---- Drag & Drop helper (local videos & external subtitles) -------------------------------- */
static int has_ext(const char *path, const char *const *exts) {
  const char *dot = strrchr(path, '.');
  if (!dot) return 0;
  for (int i = 0; exts[i]; i++) {
    if (_stricmp(dot, exts[i]) == 0) return 1;
  }
  return 0;
}

static void handle_drop_file(const char *path) {
  if (!path || !path[0]) return;
  static const char *const SUB_EXT[] = { ".srt", ".ass", ".ssa", ".vtt", ".sub", NULL };
  static const char *const VID_EXT[] = { ".mkv", ".mp4", ".avi", ".mov", ".webm", ".ts", ".m2ts", ".m4v", ".flv", ".wmv", ".mpg", ".mpeg", NULL };
  if (has_ext(path, SUB_EXT)) {
    if (player_open()) {
      if (player_drop_sub(path)) {
        const char *bn = strrchr(path, '\\');
        if (!bn) bn = strrchr(path, '/');
        char msg[256];
        snprintf(msg, sizeof msg, "%s: %s", T("Subtitle loaded"), bn ? bn + 1 : path);
        toast(msg, 2400, "dropsub");
      }
    } else {
      toast(T("Start a video first to drop subtitles onto it"), 2400, "dropsub");
    }
    return;
  }
  if (has_ext(path, VID_EXT)) {
    player_play_local(path);
    return;
  }
}

/* ---- Hot-plug Gamepad (Xbox / DualSense / Switch Pro) -> auto Couch Mode ------------------- */
#define MAX_PADS 4
static SDL_GameController *gPads[MAX_PADS];
static int stickDirX, stickDirY;
static Uint32 stickNextAt;

static void pad_add(int devIdx) {
  if (!SDL_IsGameController(devIdx)) return;
  for (int i = 0; i < MAX_PADS; i++) {
    if (!gPads[i]) {
      gPads[i] = SDL_GameControllerOpen(devIdx);
      if (gPads[i]) fprintf(stderr, "[pad] connected: %s\n", SDL_GameControllerName(gPads[i]));
      return;
    }
  }
}

static void pad_remove(SDL_JoystickID jid) {
  for (int i = 0; i < MAX_PADS; i++) {
    if (gPads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gPads[i])) == jid) {
      fprintf(stderr, "[pad] disconnected: %s\n", SDL_GameControllerName(gPads[i]));
      SDL_GameControllerClose(gPads[i]);
      gPads[i] = NULL;
      return;
    }
  }
}

static int pad_map_btn(Uint8 b) {
  switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  return K_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return K_RIGHT;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:    return K_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  return K_DOWN;
    case SDL_CONTROLLER_BUTTON_A:          return K_OK;
    case SDL_CONTROLLER_BUTTON_B:          return K_BACK;
    case SDL_CONTROLLER_BUTTON_START:      return K_PLAYPAUSE;
    case SDL_CONTROLLER_BUTTON_Y:          return K_GREEN;  /* Search */
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return player_open() ? K_REW : K_LEFT;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return player_open() ? K_FF  : K_RIGHT;
    default: return K_NONE;
  }
}

static void pad_stick_tick(void) {
  if (!stickDirX && !stickDirY) return;
  Uint32 now = SDL_GetTicks();
  if (now < stickNextAt) return;
  stickNextAt = now + 145;
  int k = stickDirX < 0 ? K_LEFT : stickDirX > 0 ? K_RIGHT : stickDirY < 0 ? K_UP : K_DOWN;
  app_key(k, 1, 1);
  app_key(k, 0, 0);
}

/* ---- Dev script helper (for automated visual verification) --------------------------------- */
static int script_key(const char *name) {
  static const struct { const char *n; int k; } M[] = {
    { "left", K_LEFT }, { "right", K_RIGHT }, { "up", K_UP }, { "down", K_DOWN },
    { "ok", K_OK }, { "back", K_BACK }, { "red", K_RED }, { "green", K_GREEN },
    { "yellow", K_YELLOW }, { "blue", K_BLUE }, { "play", K_PLAYPAUSE },
    { "chup", K_CH_UP }, { "chdown", K_CH_DOWN }
  };
  for (size_t i = 0; i < sizeof M / sizeof M[0]; i++) if (!strcmp(M[i].n, name)) return M[i].k;
  return 0;
}

static void run_script(const char *script, int frame) {
  if (!script) return;
  char buf[1024]; snprintf(buf, sizeof buf, "%s", script);
  for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
    int f = atoi(tok); char *c = strchr(tok, ':'); if (!c || f != frame) continue;
    if (!strncmp(c + 1, "move ", 5)) { float x, y; if (sscanf(c + 6, "%f %f", &x, &y) == 2) app_pointer_move(x, y); }
    else if (!strncmp(c + 1, "click ", 6)) { float x, y; if (sscanf(c + 7, "%f %f", &x, &y) == 2) { app_pointer_button(1, x, y); app_pointer_button(0, x, y); } }
    else if (!strncmp(c + 1, "rclick ", 7)) { float x, y; if (sscanf(c + 8, "%f %f", &x, &y) == 2) app_pointer_right(x, y); }
    else if (!strncmp(c + 1, "wheel ", 6)) { app_pointer_wheel(0, (float)atof(c + 7)); }
    else if (!strcmp(c + 1, "volup")) { player_vol_delta(10); }
    else if (!strcmp(c + 1, "voldown")) { player_vol_delta(-10); }
    else if (!strcmp(c + 1, "mute")) { player_toggle_mute(); }
    else { int k = script_key(c + 1); if (k) { app_key(k, 1, 0); app_key(k, 0, 0); } }
  }
}

/* ---- Desktop memory hygiene (every 4s, gentle for 8-64 GB Windows systems) ----------------- */
static void mem_guard(void) {
  static Uint32 gAt; static int gTick;
  if (SDL_GetTicks() - gAt < 4000) return;
  gAt = SDL_GetTicks();
  gTick++;
  extern void text_trim(void); extern void sb_trim_caches(int aggressive); extern float app_idle(void);
  int rss, swp; plat_mem_self(&rss, &swp);
  int fr = plat_mem_free_mb();
  if (fr >= 0 && fr < 256) {
    img_release_unused(img_budget_mb() / 2);
    gfx_pool_clear();
    text_trim();
    sb_trim_caches(0);
  } else if (gTick % 5 == 0) {
    text_gc();
    sb_trim_caches(0);
    if (app_idle() > 15.0f) gfx_pool_clear();
  }
}

static int SDLCALL win_event_watch(void *ud, SDL_Event *e) {
  (void)ud;
  if (e->type == SDL_WINDOWEVENT) {
    if (e->window.event == SDL_WINDOWEVENT_MINIMIZED) away_focus(-1);
    else if (e->window.event == SDL_WINDOWEVENT_RESTORED) away_focus(1);
  }
  return 0;
}

int main(int argc, char **argv) {
  setlocale(LC_NUMERIC, "C");
  plat_pre_init(SB_APP_ID);

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
    fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
  SDL_EnableScreenSaver();

  /* Open any gamepads already attached at launch */
  for (int i = 0; i < SDL_NumJoysticks(); i++) pad_add(i);

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

  store_init(plat_data_dir());
  { extern void profiles_account_enter(const char *); extern const char *sb_user_id(void);
    sb_profiles_init(); { extern void p2p_server_init(void); p2p_server_init(); }
    profiles_account_enter(sb_user_id()); }
  { extern void crashrep_start(void); crashrep_start(); }
  { extern void supportcard_start(int); supportcard_start(0); }

  int memMb = plat_mem_total_mb();
  int w, h; Uint32 flags;
  plat_window_size(&w, &h, &flags);
  fprintf(stderr, "[start] %d MB of RAM, Windows Desktop + Couch Edition\n", memMb);

  SDL_Window *win = SDL_CreateWindow("Stremio Origin", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
  SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : NULL;
  if (!win || !ctx) { fprintf(stderr, "window/gl init failed: %s\n", SDL_GetError()); return 1; }
  if (!gl_win_load()) { fprintf(stderr, "gl_win_load failed\n"); return 1; }

  plat_post_window(win);
  SDL_GetWindowSize(win, &w, &h);

  vsyncOn = getenv("SB_VSYNC") ? atoi(getenv("SB_VSYNC")) : (getenv("SB_HIDDEN") ? 0 : 1);
  if (SDL_GL_SetSwapInterval(vsyncOn ? -1 : 0) < 0 && vsyncOn) SDL_GL_SetSwapInterval(1);
  pace_init();
  { int hz = plat_display_hz(); if (hz >= 24 && hz <= 360) pace_set_hz(hz); }

  SDL_StopTextInput();
  int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
  fprintf(stderr, "[start] %s window %dx%d drawable %dx%d\n", plat_device_name(), w, h, dw, dh);
  if (!gfx_init(dw, dh)) return 1;
  video_set_surface(dw, dh);

  if (SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN) {
    dw = w; dh = h; gfx_resize(dw, dh);
    static GfxTarget screen;
    if (gfx_target_create(&screen, dw, dh)) gfx_set_screen_fbo(screen.fbo);
  }

  char p[1100];
  snprintf(p, sizeof p, "%s/cacert.pem", plat_asset_dir());
  net_init(p);
  cache_prune_start(1024); /* 1 GB desktop SSD poster/backdrop cache */
  snprintf(p, sizeof p, "%s/cache", store_data_dir());
  img_init(p);
  img_set_draw_scale(gfx_scale());
  img_set_budget_mb(memMb < 4000 ? 192 : memMb < 8000 ? 320 : 512);
  i18n_init(plat_asset_dir(), getenv("SB_LANG") ? getenv("SB_LANG") : store_get("uiLang", "auto"));
  if (!text_init(plat_asset_dir(), gfx_scale())) return 1;
  text_set_ui_font(store_get("uiFont", "opensans"));
  text_set_rtl(i18n_rtl());
  icon_init(plat_asset_dir());
  sb_init();
  { extern void taste_init(void); taste_init(); }
  { extern void ai_init(void); ai_init(); }
  app_init();
  player_init();

  app_register(SCR_LOGIN, &loginScreen);
  app_register(SCR_HOME, &homeScreen);
  app_register(SCR_DISC, &discScreen);
  app_register(SCR_LIB, &libScreen);
  app_register(SCR_DETAIL, &detailScreen);
  app_register(SCR_SIM, &simScreen);
  app_register(SCR_SEARCH, &searchScreen);
  app_register(SCR_SET, &setScreen);
  app_register(SCR_AI, &aiScreen);
  app_card_menu_hook = cwmenu_show;

  if (sb_signed_in() || getenv("SB_SKIP_LOGIN")) { app_go(SCR_HOME, NULL, 1); splash_start(1, 0); }
  else { app_splash_done = 1; app_go(SCR_LOGIN, NULL, 1); }

  /* Optional command-line local file launch (e.g. Open With -> StremioOrigin.exe movie.mkv) */
  if (argc > 1 && argv[1] && argv[1][0] && argv[1][0] != '{' && argv[1][0] != '-') {
    struct stat st;
    if (stat(argv[1], &st) == 0) handle_drop_file(argv[1]);
  }

  const char *shot = getenv("SB_SHOT");
  int shotAt = shot ? atoi(getenv("SB_SHOT_FRAME") ? getenv("SB_SHOT_FRAME") : "40") : -1;
  const char *script = getenv("SB_SCRIPT");
  Uint32 last = SDL_GetTicks(), fpsT = last;
  int frames = 0, fps = 0, frame = 0;
  fprintf(stderr, "[loop] start, signed in: %d\n", sb_signed_in());
  stress_init();
  SDL_AddEventWatch(win_event_watch, NULL);

  while (!app_quitting()) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) { fprintf(stderr, "[exit] SDL_QUIT\n"); app_quit(); }
      else if (e.type == SDL_DROPFILE) {
        char *fp = e.drop.file;
        if (fp) { handle_drop_file(fp); SDL_free(fp); }
      }
      else if (e.type == SDL_CONTROLLERDEVICEADDED) pad_add(e.cdevice.which);
      else if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_remove(e.cdevice.which);
      else if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
        if (e.type == SDL_CONTROLLERBUTTONDOWN && !plat_couch_mode()) plat_set_couch_mode(1);
        if (e.cbutton.button == SDL_CONTROLLER_BUTTON_X && e.type == SDL_CONTROLLERBUTTONDOWN) {
          /* X button = instant card context menu in Couch Mode */
          if (!player_open() && !app_overlay && screens[SCR] && screens[SCR]->focused && app_card_menu_hook) {
            const Item *fi = screens[SCR]->focused();
            if (fi && fi->id[0]) { sound_play(SND_HOLD); app_card_menu_hook(fi); continue; }
          }
        }
        int k = pad_map_btn(e.cbutton.button);
        if (k) app_key(k, e.type == SDL_CONTROLLERBUTTONDOWN, 0);
      }
      else if (e.type == SDL_CONTROLLERAXISMOTION) {
        int v = e.caxis.value;
        if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
          int nx = v < -16000 ? -1 : v > 16000 ? 1 : 0;
          if (nx != stickDirX) {
            stickDirX = nx;
            if (nx) {
              if (!plat_couch_mode()) plat_set_couch_mode(1);
              int k = nx < 0 ? K_LEFT : K_RIGHT;
              app_key(k, 1, 0); app_key(k, 0, 0);
              stickNextAt = SDL_GetTicks() + 340;
            }
          }
        } else if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
          int ny = v < -16000 ? -1 : v > 16000 ? 1 : 0;
          if (ny != stickDirY) {
            stickDirY = ny;
            if (ny) {
              if (!plat_couch_mode()) plat_set_couch_mode(1);
              int k = ny < 0 ? K_UP : K_DOWN;
              app_key(k, 1, 0); app_key(k, 0, 0);
              stickNextAt = SDL_GetTicks() + 340;
            }
          }
        }
      }
      else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
        SDL_Keycode sym = e.key.keysym.sym;
        Uint16 mod = e.key.keysym.mod;
        /* Native Windows Ctrl+V clipboard paste when typing */
        if (e.type == SDL_KEYDOWN && (mod & KMOD_CTRL) && sym == SDLK_v && SDL_IsTextInputActive()) {
          char *clip = SDL_GetClipboardText();
          if (clip && clip[0]) {
            for (char *q = clip; *q; q++) if (*q == '\r' || *q == '\n') *q = ' ';
            app_text(clip);
          }
          if (clip) SDL_free(clip);
          continue;
        }
        /* Desktop keyboard shortcuts (player & global) */
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
          if (player_open() && player_desktop_key((int)sym, (int)mod)) continue;
          if (!player_open() && app_desktop_shortcut((int)sym, (int)mod)) continue;
        }
        int k = plat_map_key(&e.key);
        if (k == K_BACK && sym == SDLK_ESCAPE && e.type == SDL_KEYDOWN && SCR == SCR_LOGIN) app_quit();
        if (!k && e.type == SDL_KEYDOWN && SDL_IsTextInputActive() &&
            (sym == SDLK_BACKSPACE || sym == SDLK_DELETE || e.key.keysym.scancode == SDL_SCANCODE_BACKSPACE)) {
          app_text("\b"); continue;
        }
        if (k) app_key(k, e.type == SDL_KEYDOWN, e.key.repeat);
      }
      else if (e.type == SDL_TEXTINPUT) app_text(e.text.text);
      else if (script && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEWHEEL)) {}
      else if (e.type == SDL_MOUSEMOTION) {
        if (plat_couch_mode() && (abs(e.motion.xrel) > 6 || abs(e.motion.yrel) > 6)) plat_set_couch_mode(0);
        if (w > 0 && h > 0) app_pointer_move((float)e.motion.x * SB_W / w, (float)e.motion.y * SB_H / h);
      }
      else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        float lx = w > 0 ? (float)e.button.x * SB_W / w : 0;
        float ly = h > 0 ? (float)e.button.y * SB_H / h : 0;
        if (e.button.button == SDL_BUTTON_LEFT) {
          if (e.type == SDL_MOUSEBUTTONDOWN && e.button.clicks >= 2 && player_open() && !player_tray_active() && ly < SB_H - 180) {
            plat_toggle_fullscreen();
            continue;
          }
          app_pointer_button(e.type == SDL_MOUSEBUTTONDOWN, lx, ly);
        } else if (e.button.button == SDL_BUTTON_RIGHT && e.type == SDL_MOUSEBUTTONDOWN) {
          app_pointer_right(lx, ly);
        } else if (e.button.button == SDL_BUTTON_X1 && e.type == SDL_MOUSEBUTTONDOWN) {
          app_key(K_BACK, 1, 0); app_key(K_BACK, 0, 0);
        }
      }
      else if (e.type == SDL_MOUSEWHEEL) {
        if (player_open() && !player_tray_active()) {
          if (e.wheel.y != 0) player_vol_delta(e.wheel.y > 0 ? 5 : -5);
        } else {
          float wx = (float)e.wheel.x, wy = (float)e.wheel.y;
          if (SDL_GetModState() & KMOD_SHIFT) { wx = wy; wy = 0; }
          app_pointer_wheel(wx, wy);
        }
      }
      else if (e.type == SDL_WINDOWEVENT) {
        if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
          SDL_GetWindowSize(win, &w, &h);
          SDL_GL_GetDrawableSize(win, &dw, &dh);
          if (dw > 0 && dh > 0) {
            gfx_resize(dw, dh);
            video_set_surface(dw, dh);
            img_set_draw_scale(gfx_scale());
          }
          plat_save_window_state(win);
        } else if (e.window.event == SDL_WINDOWEVENT_MOVED ||
                   e.window.event == SDL_WINDOWEVENT_MAXIMIZED ||
                   e.window.event == SDL_WINDOWEVENT_RESTORED) {
          plat_save_window_state(win);
        }
      }
    }

    pad_stick_tick();

    Uint32 now = SDL_GetTicks();
    float dt = (now - last) / 1000.0f, dtReal = dt;
    last = now;
    { float pp = (float)pace_period() / 1000.0f; if (pp <= 0) pp = 1.0f / 60.0f;
      if (dt > pp * 0.5f && dt < pp * 1.5f) dt = pp;
      else if (dt > pp * 3.0f) dt = pp * 3.0f; }

    applog_heartbeat(app_focused() && !app_behind());
    net_pump(); sb_meta_tick(); store_pump();
    { extern void coll_pump(void); coll_pump(); }
    p2p_pump();

    if (app_behind()) {
      app_tick_behind(dtReal < 0.25f ? dtReal : 0.25f);
      mem_guard();
      if (app_behind()) SDL_WaitEventTimeout(NULL, 100);
      continue;
    }

    img_frame(); img_pump();
    run_script(script, frame);
    stress_tick();

    /* Dev screen open hook (for local visual verification) */
    if (frame == (getenv("SB_OPEN_AT") ? atoi(getenv("SB_OPEN_AT")) : 120) && getenv("SB_OPEN")) {
      const char *o = getenv("SB_OPEN"); DetailParams dp; memset(&dp, 0, sizeof dp);
      if (!strncmp(o, "detail:", 7)) {
        const char *c = strchr(o + 7, ':');
        if (c) {
          snprintf(dp.it.type, sizeof dp.it.type, "%.*s", (int)(c - o - 7), o + 7);
          snprintf(dp.it.id, sizeof dp.it.id, "%s", c + 1);
          app_go(SCR_DETAIL, &dp, 0);
        }
      } else if (!strcmp(o, "lib")) app_go(SCR_LIB, NULL, 0);
      else if (!strcmp(o, "disc")) app_go(SCR_DISC, NULL, 0);
      else if (!strncmp(o, "settings:", 9)) { extern void settings_dev_open(const char *); app_go(SCR_SET, NULL, 0); settings_dev_open(o + 9); }
      else if (!strncmp(o, "search:", 7)) { extern void search_dev_query(const char *); app_go(SCR_SEARCH, NULL, 0); search_dev_query(o + 7); }
    }
    if (frame == 90 && getenv("SB_PLAY")) {
      Stream st; memset(&st, 0, sizeof st);
      snprintf(st.url, sizeof st.url, "%s", getenv("SB_PLAY"));
      snprintf(st.name, sizeof st.name, "Desktop\n1080p");
      snprintf(st.title, sizeof st.title, "%s", getenv("SB_PLAY_TITLE") ? getenv("SB_PLAY_TITLE") : "Local Video");
      snprintf(st.addon, sizeof st.addon, "Local");
      app_play(&st, "movie", "tt0000001", "", 0);
    }

    Uint32 tCpu0 = SDL_GetTicks();
    text_frame_begin();
    video_ss_tick();
    { extern void crashrep_tick(void); crashrep_tick(); }
    app_tick(dt);
    splash_tick(dt);

    { extern uint32_t hub_frame_clear(uint32_t page, int live); int lv = player_live(); gfx_begin(hub_frame_clear(lv ? RGBA(0, 0, 0, 0) : PAGE, lv)); }
    { extern void video_win_draw(void); video_win_draw(); }
    app_draw();
    splash_draw();
    app_clock_top();
    castlink_draw();
    nerds_draw();

    if (getenv("SB_STATS")) {
      char fs[96];
      snprintf(fs, sizeof fs, "%d fps  %d calls  %d quads  %d MB", fps, gfx_draw_calls(), gfx_quads(), img_used_mb());
      text_draw(fs, 1870, 1030, 22, 500, WHITE_A(140), 0, 0, ALIGN_RIGHT);
    }
    gfx_end();
    img_release_unused(0);
    Uint32 tCpu1 = SDL_GetTicks();
    SDL_GL_SwapWindow(win);
    Uint32 tSwap = SDL_GetTicks();

    nerds_frame((float)(tCpu1 - tCpu0), gfx_draw_calls(), gfx_quads());
    if (!vsyncOn) pace_wait((double)(tSwap - tCpu0)); else pace_observe();

    frames++; frame++;
    if (frame == 10) crashrep_stage(NULL);
    if (frame == 1 || frame == 10 || frame % 300 == 0) {
      fprintf(stderr, "[frame] %d drawn, %d fps, %d MB imgs, %d calls %d quads\n",
              frame, fps, img_used_mb(), gfx_draw_calls(), gfx_quads());
    }
    if (SDL_GetTicks() - fpsT >= 1000) { fps = frames; frames = 0; fpsT = SDL_GetTicks(); }
    mem_guard();

    if (shot && frame == shotAt) {
      screenshot(shot, dw, dh);
      if (getenv("SB_SHOT_EXIT")) app_quit();
    }
  }

  for (int i = 0; i < MAX_PADS; i++) if (gPads[i]) { SDL_GameControllerClose(gPads[i]); gPads[i] = NULL; }
  plat_keep_awake(0);
  plat_save_window_state(win);
  applog_heartbeat(0);
  fprintf(stderr, "[exit] after %d frames\n", frame);
  p2p_shutdown();
  store_flush();
  SDL_GL_DeleteContext(ctx);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
