/* Compact Home layout module (stored ID "5") — Plex / Jellyfin scannable layout:
 * calm obsidian backdrop, clean centered summary, borderless 7-up 2:3 poster shelf. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/icon.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_marquee_veils(uint32_t themeCol, float a) {
  (void)themeCol;
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  float m = 1.0f - 0.80f * btr_melt();
  /* Pure neutral obsidian vignette — zero purple radial haze */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.64f * a * m));
  ds_scrim_neutral_left(520.0f, SB_H, 0.72f * a * m, 0);
  ds_scrim_neutral_left(520.0f, SB_H, 0.72f * a * m, 1);
  ds_scrim_neutral_top(tok->scrimTopH, tok->scrimTopAlpha * a);
  ds_scrim_neutral_bot(tok->scrimBotY, SB_H - tok->scrimBotY, tok->scrimBotAlpha * a * m);
}

void home_marquee_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  SpotlightGeom sg = home_spotlight_geom(SB_W, SB_H);
  float cx = SB_W * 0.5f;
  float maxW = tok->heroMaxW;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID);
  int resume = h->it->cw && h->it->progress > 0 && !chan && !all;
  float pH = 48.0f;
  float curBot = sg.stage.y + sg.stage.h - 10.0f;
  float ctaY = curBot - pH;
  curBot = ctaY - 18.0f;

  int dn = 0;
  const char *dd = (!chan && !all) ? ops->desc_fit_w(h->desc, 840.0f, 2, (int)tok->heroDescPx, 400, &dn) : "";
  float descH = dn ? dn * tok->heroDescLh : 0.0f;
  float descY = curBot - descH;
  if (descH > 0) curBot = descY - 12.0f;

  float progH = resume ? 14.0f : 0.0f;
  float progY = curBot - progH + 4.0f;
  if (resume) curBot = progY - 10.0f;

  float metaH = text_line_height(22);
  float metaY = curBot - metaH;
  curBot = metaY - 14.0f;
  float titleBot = curBot;

  gfx_opacity_push(h->alpha);
  gfx_opacity_push(h->titleA);
  float titleTop = titleBot;
  if (all) {
    titleTop = titleBot - 96.0f;
    livewall_word(cx, titleTop, 96, maxW, ALIGN_CENTER);
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 62, 700, -1.2f);
    if (nl < 1) nl = 1;
    titleTop = titleBot - nl * 68.0f;
    text_draw_wrapped(h->name, cx, titleTop, maxW, 2, 62, 700, DS_TEXT_1, -1.2f, ALIGN_CENTER, 68.0f);
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      titleTop = titleBot - lh;
      gfx_image(lt, cx - lw * 0.5f, titleTop, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
    } else {
      int fpx = h->homeName > 1 ? 54 : DS_T_DISPLAY;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 700, -1.4f);
      if (nl < 1) nl = 1;
      float lhh = fpx * 1.06f;
      titleTop = titleBot - nl * lhh;
      text_draw_wrapped(h->name, cx, titleTop, maxW, 2, fpx, 700, DS_TEXT_1, -1.4f, ALIGN_CENTER, lhh);
    }
  }

  /* Plain centered eyebrow label — zero bordered pill clutter */
  if (chan || all) {
    text_draw(T("LIVE"), cx, titleTop - 32.0f, DS_T_MICRO, 700, RGB(0xe5, 0x39, 0x35), 2.4f, 0, ALIGN_CENTER);
  } else {
    const char *eyebrow = (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : "";
    if (eyebrow && eyebrow[0]) {
      text_draw(eyebrow, cx, titleTop - 32.0f, DS_T_MICRO, 600, DS_TEXT_3, 1.4f, 520.0f, ALIGN_CENTER);
    }
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  if (h->metaLine && h->metaLine[0]) {
    text_draw(h->metaLine, cx, metaY, 22, 500, DS_TEXT_2, 0.1f, maxW, ALIGN_CENTER);
  }
  if (resume) {
    ds_progress(cx - 120.0f, progY, 240.0f, 4.0f, h->it->progress, DS_TEXT_1);
  }
  if (dn > 0) {
    text_draw_wrapped(dd, cx, descY, 840.0f, dn, (int)tok->heroDescPx, 400, DS_TEXT_1, 0, ALIGN_CENTER, tok->heroDescLh);
  }
  gfx_opacity_pop();

  if (!all) {
    const char *pLb = T(resume ? "Resume" : "Play");
    const char *sLb = T("Details");
    float pW = 24.0f * 2.0f + 18.0f + 10.0f + text_width(pLb, 20, 700, 0);
    float sW = 24.0f * 2.0f + text_width(sLb, 20, 600, 0);
    float sx = cx - (pW + 14.0f + sW) * 0.5f;
    gfx_opacity_push(h->titleA);
    if (ops->hit_cta) ops->hit_cta(sx, ctaY, pW, pH, 0);
    ds_button(sx, ctaY, pH, pLb, "play", 1, 0, 0);
    float dx = sx + pW + 14.0f;
    if (ops->hit_cta) ops->hit_cta(dx, ctaY, sW, pH, 1);
    ds_button(dx, ctaY, pH, sLb, NULL, 0, 0, 0);
    gfx_opacity_pop();
  }

  gfx_opacity_pop();
}

void home_marquee_row_title(const char *title, int shape, float y, float gScale, int titlePx, int rtl) {
  (void)gScale;
  float x = rtl ? SB_W - 96.0f : 96.0f;
  int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  if (shape) {
    const char *t10 = T("TOP 10");
    float maxTw = SB_W - 420.0f;
    float bw = text_width(t10, 14, 700, 1.4f);
    text_draw(t10, x, y + 6.0f, 14, 700, DS_TEXT_3, 1.4f, 0, al);
    text_draw(title, rtl ? x - bw - 14.0f : x + bw + 14.0f, y, titlePx, 600, DS_TEXT_1, -0.3f, maxTw, al);
  } else {
    text_draw(title, x, y, titlePx, 600, DS_TEXT_1, -0.3f, SB_W - 360.0f, al);
  }
}

void home_marquee_top10_num(int idx, float x, float y, float cw, float ch, uint32_t accent, int rtl) {
  (void)ch; (void)accent;
  if (idx < 0 || idx >= 10) return;
  char nb[8];
  snprintf(nb, sizeof nb, "%d", idx + 1);
  float bw = text_width(nb, 15, 700, 0) + 18.0f, bh = 26.0f;
  float bx = rtl ? x + cw - 10.0f - bw : x + 10.0f;
  float by = y + 10.0f;
  gfx_rrect(bx, by, bw, bh, 6.0f, 0xD009090Bu);
  text_draw(nb, bx + bw * 0.5f, by + bh * 0.5f - text_line_height(15) * 0.5f, 15, 700, DS_TEXT_1, 0, 0, ALIGN_CENTER);
}
