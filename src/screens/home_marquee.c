/* Spotlight Home layout module (stored ID "5") — Symmetrical centered theatrical stage
 * with dynamic-accent radial spotlight and floating bottom showcase dock. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/icon.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_marquee_veils(uint32_t themeCol, float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  float m = 1.0f - 0.78f * btr_melt();
  uint32_t pg = tok->pageBg & 0x00ffffffu;
  /* Soft full-canvas theatrical dimming + edge vignette (no hard left black slab) */
  gfx_rect(0, 0, SB_W, SB_H, pg | ((uint32_t)(124.0f * a * m) << 24));
  gfx_rrect_h(0, 0, 520.0f, SB_H, 0, pg | ((uint32_t)(210.0f * a * m) << 24), pg);
  gfx_rrect_h(SB_W - 520.0f, 0, 520.0f, SB_H, 0, pg, pg | ((uint32_t)(210.0f * a * m) << 24));
  /* Centered radial stage glow tinted with dynamic accent + subtle inner highlight core */
  gfx_alpha_tex(gfx_radial_tex(), SB_W * 0.5f - 880.0f, -150.0f, 1760.0f, 1020.0f,
                col_alpha(themeCol, 0.28f * a * m));
  gfx_alpha_tex(gfx_radial_tex(), SB_W * 0.5f - 440.0f, 100.0f, 880.0f, 440.0f,
                col_alpha(col_mix(themeCol, WHITE_A(255), 0.30f), 0.12f * a * m));
  /* Strong top and bottom theatrical anchors */
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, pg, pg | ((uint32_t)(255.0f * tok->scrimBotAlpha * a) << 24));
}

void home_marquee_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_MARQUEE);
  SpotlightGeom sg = home_spotlight_geom(SB_W, SB_H);
  float cx = SB_W * 0.5f;
  float maxW = tok->heroMaxW;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID);
  int resume = h->it->cw && h->it->progress > 0 && !chan && !all;
  float pH = ops->play_h(24);
  /* Bottom-up vertical stack inside the centered stage */
  float curBot = sg.stage.y + sg.stage.h - 6.0f;
  float ctaY = curBot - pH;
  curBot = ctaY - 18.0f;

  int dn = 0;
  const char *dd = (!chan && !all) ? ops->desc_fit_w(h->desc, 860.0f, 2, (int)tok->heroDescPx, 500, &dn) : "";
  float descH = dn ? dn * tok->heroDescLh : 0.0f;
  float descY = curBot - descH;
  if (descH > 0) curBot = descY - 12.0f;

  float castH = (!chan && !all && h->castLine && h->castLine[0]) ? text_line_height(20) + 4.0f : 0.0f;
  float castY = curBot - castH;
  if (castH > 0) curBot = castY - 10.0f;

  float progH = resume ? 16.0f : 0.0f;
  float progY = curBot - progH + 4.0f;
  if (resume) curBot = progY - 12.0f;

  float metaH = text_line_height(24);
  float metaY = curBot - metaH;
  curBot = metaY - 16.0f;

  float titleBot = curBot;

  gfx_opacity_push(h->alpha);

  /* Centered title / clearlogo */
  gfx_opacity_push(h->titleA);
  float titleTop = titleBot;
  if (all) {
    titleTop = titleBot - 102.0f;
    livewall_word(cx, titleTop, 102, maxW, ALIGN_CENTER);
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 74, 800, -1.4f);
    if (nl < 1) nl = 1;
    titleTop = titleBot - nl * 78.0f;
    text_draw_wrapped(h->name, cx, titleTop, maxW, 2, 74, 800, WHITE_A(255), -1.4f, ALIGN_CENTER, 78.0f);
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      titleTop = titleBot - lh;
      gfx_image(lt, cx - lw * 0.5f, titleTop, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
    } else {
      int fpx = h->homeName > 1 ? 62 : 76;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 800, -1.6f);
      if (nl < 1) nl = 1;
      float lhh = fpx * 1.05f;
      titleTop = titleBot - nl * lhh;
      text_draw_wrapped(h->name, cx, titleTop, maxW, 2, fpx, 800, WHITE_A(255), -1.6f, ALIGN_CENTER, lhh);
    }
  }

  /* Centered eyebrow pill floating above title (centered red LIVE pill on channels) */
  if (chan || all) {
    const char *lb = T("LIVE");
    float kw = text_width(lb, 15, 800, 1.8f);
    float bw = kw + 48.0f, bh = 32.0f, bx = cx - bw * 0.5f, by = titleTop - bh - 18.0f;
    if (by < 104.0f) by = 104.0f;
    gfx_rrect(bx, by, bw, bh, 16.0f, RGBA(0xd8, 0x32, 0x3c, 232));
    gfx_ring(bx, by, bw, bh, 16.0f, 1.1f, RGBA(255, 130, 130, 150));
    gfx_circle(bx + 18.0f, by + bh * 0.5f, 4.5f, WHITE_A(255));
    text_draw(lb, bx + 32.0f, by + bh * 0.5f - text_line_height(15) * 0.5f, 15, 800, WHITE_A(255), 1.8f, 0, ALIGN_LEFT);
  } else {
    const char *eyebrow = (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : T("Featured");
    float kw = text_width(eyebrow, 15, 800, 1.8f);
    if (kw > 520.0f) kw = 520.0f;
    float bw = kw + 52.0f, bh = 32.0f, bx = cx - bw * 0.5f, by = titleTop - bh - 18.0f;
    if (by < 104.0f) by = 104.0f;
    gfx_rrect(bx, by, bw, bh, 16.0f, RGBA(14, 15, 22, 180));
    gfx_ring(bx, by, bw, bh, 16.0f, 1.1f, col_alpha(ACC | 0xff000000u, 0.65f));
    gfx_circle(bx + 18.0f, by + bh * 0.5f, 4.5f, col_mix(ACC, WHITE_A(255), 0.25f) | 0xff000000u);
    text_draw(eyebrow, bx + 32.0f, by + bh * 0.5f - text_line_height(15) * 0.5f, 15, 800, WHITE_A(245), 1.8f, 520.0f, ALIGN_LEFT);
  }
  gfx_opacity_pop();

  /* Centered metadata, progress, cast & synopsis */
  gfx_opacity_push(h->metaA);
  if (h->metaLine && h->metaLine[0]) {
    text_draw(h->metaLine, cx, metaY, 24, 600, WHITE_A(232), 0.2f, maxW, ALIGN_CENTER);
  }
  if (resume) {
    float pw = 280.0f, px0 = cx - pw * 0.5f;
    float fill = pw * clampf(h->it->progress, 0.0f, 1.0f);
    gfx_rrect(px0, progY, pw, 6.0f, 3.0f, WHITE_A(65));
    if (fill >= 1.0f) gfx_rrect(px0, progY, fill, 6.0f, 3.0f, col_mix(ACC, WHITE_A(255), 0.18f) | 0xff000000u);
  }
  if (castH > 0) {
    char cl[240];
    snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
    text_draw(cl, cx, castY, 20, 500, WHITE_A(198), 0, 920.0f, ALIGN_CENTER);
  }
  if (dn > 0) {
    text_draw_wrapped(dd, cx, descY, 860.0f, dn, (int)tok->heroDescPx, 500, WHITE_A(240), 0, ALIGN_CENTER, tok->heroDescLh);
  }
  gfx_opacity_pop();

  /* Centered primary + secondary action pill row */
  if (!all) {
    const char *pLb = T(resume ? "Resume" : "Play");
    const char *sLb = T("Details");
    float pW = 30.0f + 18.0f + 10.0f + text_width(pLb, 22, 700, 0) + 32.0f;
    float sW = 30.0f + text_width(sLb, 21, 600, 0) + 30.0f;
    float totW = pW + 16.0f + sW;
    float sx = cx - totW * 0.5f;
    gfx_opacity_push(h->titleA);
    if (ops->hit_cta) ops->hit_cta(sx, ctaY, pW, pH, 0);
    gfx_shadow(sx, ctaY + 6.0f, pW, pH, pH * 0.5f, 22.0f, BLACK_A(135));
    gfx_rrect(sx, ctaY, pW, pH, pH * 0.5f, WHITE_A(252));
    icon_draw("play", sx + 28.0f, ctaY + (pH - 20.0f) * 0.5f, 20.0f, RGBA(14, 15, 22, 255));
    text_draw(pLb, sx + 56.0f, ctaY + pH * 0.5f - text_line_height(22) * 0.5f, 22, 700, RGBA(14, 15, 22, 255), 0, 0, ALIGN_LEFT);
    float dx = sx + pW + 16.0f;
    if (ops->hit_cta) ops->hit_cta(dx, ctaY, sW, pH, 1);
    gfx_rrect(dx, ctaY, sW, pH, pH * 0.5f, RGBA(20, 22, 32, 196));
    gfx_ring(dx, ctaY, sW, pH, pH * 0.5f, 1.35f, WHITE_A(98));
    text_draw(sLb, dx + sW * 0.5f, ctaY + pH * 0.5f - text_line_height(21) * 0.5f, 21, 600, WHITE_A(250), 0, 0, ALIGN_CENTER);
    gfx_opacity_pop();
  }

  gfx_opacity_pop();
}

void home_marquee_row_title(const char *title, int shape, float y, float gScale, int titlePx, int rtl) {
  (void)gScale;
  float cx = SB_W * 0.5f;
  if (shape) {
    const char *t10 = "TOP 10";
    float maxTw = SB_W - 560.0f;
    float bw = text_width(t10, 14, 800, 1.4f) + 22.0f;
    float tw = text_width(title, titlePx, 800, -0.3f);
    if (tw > maxTw) tw = maxTw;
    float tot = bw + 14.0f + tw;
    float sx = cx - tot * 0.5f;
    float bx = rtl ? sx + tw + 14.0f : sx;
    gfx_rrect(bx, y + 4.0f, bw, 26.0f, 13.0f, col_alpha(ACC | 0xff000000u, 0.92f));
    text_draw(t10, bx + bw * 0.5f, y + 17.0f - text_line_height(14) * 0.5f, 14, 800, ACC_FG, 1.4f, 0, ALIGN_CENTER);
    text_draw(title, rtl ? sx + tw : sx + bw + 14.0f, y, titlePx, 800, WHITE_A(250), -0.3f, maxTw, rtl ? ALIGN_RIGHT : ALIGN_LEFT);
  } else {
    text_draw(title, cx, y, titlePx, 800, WHITE_A(248), -0.3f, SB_W - 420.0f, ALIGN_CENTER);
  }
}

void home_marquee_top10_num(int idx, float x, float y, float cw, float ch, uint32_t accent, int rtl) {
  (void)ch;
  if (idx < 0 || idx >= 10) return;
  char nb[8];
  snprintf(nb, sizeof nb, "#%d", idx + 1);
  float bw = text_width(nb, 17, 900, 0.4f) + 22.0f, bh = 30.0f;
  float bx = rtl ? x + cw - 12.0f - bw : x + 12.0f;
  float by = y + 12.0f;
  gfx_shadow(bx, by + 3.0f, bw, bh, 15.0f, 10.0f, BLACK_A(150));
  gfx_rrect(bx, by, bw, bh, 15.0f, col_alpha(accent | 0xff000000u, 0.94f));
  text_draw(nb, bx + bw * 0.5f, by + bh * 0.5f - text_line_height(17) * 0.5f, 17, 900, ACC_FG, 0.4f, 0, ALIGN_CENTER);
}
