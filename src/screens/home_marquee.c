/* Compact Home layout module (stored ID "5") — Luminous theatrical stage + floating frosted glass dock. */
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
  /* Luminous cinema artwork across the whole TV — gentle framing only */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.28f * a * m));
  ds_scrim_neutral_left(520.0f, SB_H, 0.42f * a * m, 0);
  ds_scrim_neutral_left(520.0f, SB_H, 0.42f * a * m, 1);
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
  float pH = 60.0f;
  float curBot = sg.stage.y + sg.stage.h - 12.0f;
  float ctaY = curBot - pH;
  curBot = ctaY - 18.0f;

  int dn = 0;
  const char *dd = (!chan && !all) ? ops->desc_fit_w(h->desc, 960.0f, 2, (int)tok->heroDescPx, 400, &dn) : "";
  float descH = dn ? dn * tok->heroDescLh : 0.0f;
  float descY = curBot - descH;
  if (descH > 0) curBot = descY - 12.0f;

  float progH = resume ? 16.0f : 0.0f;
  float progY = curBot - progH + 4.0f;
  if (resume) curBot = progY - 12.0f;

  float metaH = text_line_height(27);
  float metaY = curBot - metaH - 42.0f;
  curBot = metaY - 14.0f;
  float titleBot = curBot;

  gfx_opacity_push(h->alpha);
  gfx_opacity_push(h->titleA);
  float titleTop = titleBot;
  if (all) {
    titleTop = titleBot - 102.0f;
    livewall_word(cx, titleTop, 102, maxW, ALIGN_CENTER);
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 66, 700, -1.2f);
    if (nl < 1) nl = 1;
    titleTop = titleBot - nl * 72.0f;
    text_draw_wrapped(h->name, cx, titleTop, maxW, 2, 66, 700, DS_TEXT_1, -1.2f, ALIGN_CENTER, 72.0f);
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      titleTop = titleBot - lh;
      gfx_image(lt, cx - lw * 0.5f, titleTop, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
    } else {
      int fpx = h->homeName > 1 ? 58 : 70;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 700, -1.4f);
      if (nl < 1) nl = 1;
      float lhh = fpx * 1.05f;
      titleTop = titleBot - nl * lhh;
      text_draw_wrapped(h->name, cx, titleTop, maxW, 2, fpx, 700, DS_TEXT_1, -1.4f, ALIGN_CENTER, lhh);
    }
  }

  /* Crisp centered eyebrow */
  if (chan || all) {
    text_draw(T("LIVE"), cx, titleTop - 40.0f, 20, 700, RGB(0xe5, 0x39, 0x35), 2.4f, 0, ALIGN_CENTER);
  } else {
    const char *eyebrow = (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : "";
    if (eyebrow && eyebrow[0]) {
      text_draw(eyebrow, cx, titleTop - 40.0f, 20, 600, WHITE_A(222), 1.4f, 680.0f, ALIGN_CENTER);
    }
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  if (h->mpL && (h->mpL->w > 0 || (h->metaLine && h->metaLine[0]))) {
    meta_draw_p(h->mpL, cx, metaY - 4.0f, WHITE_A(236), ALIGN_CENTER);
  }
  float bdgH = hero_badges_draw(h->it, cx, metaY + metaH + 4.0f, ALIGN_CENTER, 20, 0);
  (void)bdgH;
  if (resume) {
    ds_progress(cx - 140.0f, progY, 280.0f, 4.5f, h->it->progress, ACC2 | 0xff000000u);
  }
  if (dn > 0) {
    text_draw_wrapped(dd, cx, descY, 960.0f, dn, (int)tok->heroDescPx, 400, WHITE_A(240), 0, ALIGN_CENTER, tok->heroDescLh);
  }
  gfx_opacity_pop();

  if (!all) {
    const char *pLb = T(resume ? "Resume" : "Play");
    const char *sLb = T("Details");
    int inLib = h->it && lib_has(h->it->id);
    const char *lLb = T(inLib ? "In Library" : "Library");
    float pW = 28.0f * 2.0f + 25.0f + 11.0f + text_width(pLb, 25, 700, 0);
    float sW = 28.0f * 2.0f + text_width(sLb, 25, 600, 0);
    float lW = 28.0f * 2.0f + 25.0f + 11.0f + text_width(lLb, 25, 600, 0);
    float shW = pH;
    float sx = cx - (pW + 14.0f + sW + 14.0f + lW + 14.0f + shW) * 0.5f;
    gfx_opacity_push(h->titleA);
    if (ops->hit_cta) ops->hit_cta(sx, ctaY, pW, pH, 0);
    home_cta_button(sx, ctaY, pH, pLb, "play", 1, h->ctaFocus == 0, 0);
    float dx = sx + pW + 14.0f;
    if (ops->hit_cta) ops->hit_cta(dx, ctaY, sW, pH, 1);
    home_cta_button(dx, ctaY, pH, sLb, NULL, 0, h->ctaFocus == 1, 0);
    float lx = dx + sW + 14.0f;
    if (ops->hit_cta) ops->hit_cta(lx, ctaY, lW, pH, 3);
    home_cta_button(lx, ctaY, pH, lLb, inLib ? "check" : "plus", 0, h->ctaFocus == 2, 0);
    float shx = lx + lW + 14.0f;
    if (ops->hit_cta) ops->hit_cta(shx, ctaY, shW, pH, 4);
    home_cta_button(shx, ctaY, pH, NULL, "pf_shuffle", 0, h->ctaFocus == 3, 0);
    gfx_opacity_pop();
  }

  gfx_opacity_pop();
}

void home_marquee_row_title(const char *title, int shape, float y, float gScale, int titlePx, int rtl) {
  (void)gScale;
  float x = rtl ? SB_W - 124.0f : 124.0f;
  int al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  if (shape) {
    const char *t10 = T("TOP 10");
    float maxTw = SB_W - 460.0f;
    float bw = text_width(t10, 18, 700, 1.2f) + 22.0f;
    float bx = rtl ? x - bw : x;
    gfx_rrect(bx, y + 3.0f, bw, 32.0f, 8.0f, WHITE_A(22));
    gfx_ring(bx, y + 3.0f, bw, 32.0f, 8.0f, 1.0f, WHITE_A(40));
    text_draw(t10, bx + bw * 0.5f, y + 19.0f - text_line_height(18) * 0.5f, 18, 700, WHITE_A(246), 1.0f, 0, ALIGN_CENTER);
    text_draw(title, rtl ? bx - 14.0f : bx + bw + 14.0f, y, titlePx, 600, DS_TEXT_1, -0.3f, maxTw, al);
  } else {
    text_draw(title, x, y, titlePx, 600, DS_TEXT_1, -0.3f, SB_W - 400.0f, al);
  }
}

void home_marquee_top10_num(int idx, float x, float y, float cw, float ch, uint32_t accent, int rtl) {
  (void)ch; (void)accent;
  if (idx < 0 || idx >= 10) return;
  char nb[8];
  snprintf(nb, sizeof nb, "%d", idx + 1);
  float bw = text_width(nb, 20, 700, 0) + 22.0f, bh = 34.0f;
  float bx = rtl ? x + cw - 10.0f - bw : x + 10.0f;
  float by = y + 10.0f;
  gfx_rrect(bx, by, bw, bh, 8.0f, 0xCC09090Bu);
  gfx_ring(bx, by, bw, bh, 8.0f, 1.0f, WHITE_A(48));
  text_draw(nb, bx + bw * 0.5f, by + bh * 0.5f - text_line_height(20) * 0.5f, 20, 700, DS_TEXT_1, 0, 0, ALIGN_CENTER);
}
