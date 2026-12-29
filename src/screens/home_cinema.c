/* Split Home layout module (stored ID "1") — Full-canvas 40/60 frosted glass editorial split.
 * Left: real frosted glass editorial card (matching v1.2.73 Detail panel).
 * Right: expansive unobstructed rounded artwork & trailer viewport.
 * Bottom: full-width 16:9 filmstrip. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "core/tmdb.h"
#include "screens/btrailer.h"
#include "ui/ds.h"
#include "ui/gfx.h"
#include "ui/img.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_cinema_veils(float a) {
  if (a <= 0.003f) return;
  float m = 1.0f - 0.25f * btr_melt();
  /* Translucent obsidian wash — backdrop colors glow behind the frosted editorial card */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.54f * a * m));
  ds_scrim_neutral_top(148.0f, 0.54f * a);
  ds_scrim_neutral_bot(660.0f, SB_H - 660.0f, 0.66f * a * m);
}

void home_cinema_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  SplitGeom sg = home_split_geom_at(SB_W, SB_H, ops->ci_base() - 28.0f, rtl);
  FxRect info = sg.info;
  float padX = 34.0f, padY = 30.0f;
  float ix = rtl ? info.x + info.w - padX : info.x + padX;
  float maxW = info.w - padX * 2.0f;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID);
  int resume = h->it->cw && h->it->progress > 0 && !chan && !all;

  gfx_opacity_push(h->alpha);

  /* Real reactive Liquid Glass editorial card (optical refraction + live accent tint + prism rim) */
  home_glass_panel_rx(info.x, info.y, info.w, info.h, tok->panelRadius, 118, 1.0f, resume ? 0.62f : 0.36f, 0.55f, 4);

  float curY = info.y + padY;
  const char *tag = (all || chan) ? T("LIVE") : (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : "";
  if (tag && tag[0]) {
    float th = 38.0f, tw = text_width(tag, 20, 700, 0.8f) + 28.0f + ((all || chan) ? 16.0f : 0.0f);
    if (tw > maxW) tw = maxW;
    float tx0 = rtl ? ix - tw : ix;
    gfx_rrect(tx0, curY, tw, th, th * 0.5f, RGBA(11, 12, 16, 214));
    gfx_ring(tx0, curY, tw, th, th * 0.5f, 1.0f, (all || chan) ? RGBA(229, 57, 53, 108) : WHITE_A(44));
    if (all || chan) gfx_circle(tx0 + 16.0f, curY + th * 0.5f, 4.5f, RGB(0xe5, 0x39, 0x35));
    text_draw(tag, tx0 + ((all || chan) ? 28.0f : 14.0f), curY + (th - text_line_height(20)) * 0.5f, 20, 700, WHITE_A(248), 0.8f, tw - 28.0f, ALIGN_LEFT);
    curY += th + 14.0f;
  }

  gfx_opacity_push(h->titleA);
  if (all) {
    livewall_word(ix, curY, 96, maxW, al);
    curY += 110.0f;
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 60, 700, -1.2f);
    if (nl < 1) nl = 1;
    text_draw_wrapped(h->name, ix, curY, maxW, 2, 60, 700, DS_TEXT_1, -1.2f, al, 66.0f);
    curY += nl * 66.0f + 16.0f;
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      gfx_image(lt, rtl ? ix - lw : ix, curY, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
      curY += lh + 20.0f;
    } else {
      int fpx = h->homeName > 1 ? 52 : 62;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 700, -1.3f);
      if (nl < 1) nl = 1;
      text_draw_wrapped(h->name, ix, curY, maxW, 2, fpx, 700, DS_TEXT_1, -1.3f, al, fpx * 1.05f);
      curY += nl * fpx * 1.05f + 16.0f;
    }
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  if (chan || all) {
    ops->chan_mark(h, ix, curY, 1.08f, 0, 0);
    curY += 56.0f;
  } else {
    float fw = ops->facts_draw(ops->board, h->mpL, ix, curY, 26, WHITE_A(232), resume ? maxW - 210.0f : maxW, 1);
    if (resume) ds_progress(rtl ? ix - fw - 20.0f - 170.0f : ix + fw + 20.0f, curY + text_line_height(26) * 0.5f - 2.0f, 170.0f, 4.5f, h->it->progress, ACC2 | 0xff000000u);
    curY += text_line_height(26) + 10.0f;
    { float bdgH = hero_badges_draw(h->it, ix, curY, al, 20, 0); if (bdgH > 0) curY += bdgH + 12.0f; else curY += 8.0f; }

    gfx_rect(info.x + padX, curY, maxW, 1.0f, WHITE_A(28));
    curY += 16.0f;

    if (h->castLine && h->castLine[0]) {
      char cl[240];
      snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
      text_draw(cl, ix, curY, 23, 500, WHITE_A(204), 0, maxW, al);
      curY += text_line_height(23) + 12.0f;
    }

    float pH = 60.0f;
    float availDesc = (info.y + info.h - padY - pH - 18.0f) - curY;
    int maxLines = (int)(availDesc / tok->heroDescLh);
    if (maxLines > 4) maxLines = 4;
    if (maxLines >= 1 && h->desc && h->desc[0]) {
      int dn = 0;
      const char *dd = ops->desc_fit_w(h->desc, maxW, maxLines, (int)tok->heroDescPx, 400, &dn);
      if (dn > 0) text_draw_wrapped(dd, ix, curY, maxW, dn, (int)tok->heroDescPx, 400, WHITE_A(240), 0, al, tok->heroDescLh);
    }
  }
  gfx_opacity_pop();

  if (!all) {
    float pH = 60.0f;
    float pY = info.y + info.h - padY - pH;
    const char *pLb = T(resume ? "Resume" : "Play");
    float pW = home_cta_button(ix, pY, pH, pLb, "play", 1, h->ctaFocus == 0, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? ix - pW : ix, pY, pW, pH, 0);
    float dX = rtl ? ix - pW - 12.0f : ix + pW + 12.0f;
    float dW = home_cta_button(dX, pY, pH, T("Details"), NULL, 0, h->ctaFocus == 1, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? dX - dW : dX, pY, dW, pH, 1);
    float lX = rtl ? dX - dW - 12.0f : dX + dW + 12.0f;
    int inLib = h->it && lib_has(h->it->id);
    float lW = home_cta_button(lX, pY, pH, T(inLib ? "In Library" : "Library"), inLib ? "check" : "plus", 0, h->ctaFocus == 2, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? lX - lW : lX, pY, lW, pH, 3);
    float sX = rtl ? lX - lW - 12.0f : lX + lW + 12.0f;
    float sW = home_cta_button(sX, pY, pH, NULL, "pf_shuffle", 0, h->ctaFocus == 3, rtl);
    if (ops->hit_cta) ops->hit_cta(rtl ? sX - sW : sX, pY, sW, pH, 4);
  }

  gfx_opacity_pop();
}

void home_cinema_card_words(const HomeHostOps *ops, int shape, int idx, const Item *it, float x, float y, float w, float h) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float pad = 16, sx = rtl ? x + w - pad : x + pad;
  gfx_rrect_v(x, y + h * 0.40f, w, h * 0.60f, 16.0f, BLACK_A(0), BLACK_A(225));
  char lu[512];
  const TmdbLoc *tl = tmdb_wanted(it->id) ? tmdb_loc(it->type, it->id, 1) : NULL;
  if (tl && tl->logo && tl->logo[0]) snprintf(lu, sizeof lu, "%s", tl->logo);
  else sb_logo_of(it, lu, sizeof lu);
  float lw, lh; GLuint lt;
  if (lu[0] && !img_failed(lu) && ops->logo_fit(lu, w * 0.56f, h * 0.30f, &lw, &lh, &lt))
    gfx_image(lt, rtl ? sx - lw : sx, y + h - pad - lh, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
  else
    text_draw(card_loc_name(it), sx, y + h - pad - text_line_height(26), 26, 600, DS_TEXT_1, -0.3f, w - 2 * pad, al);
  if (shape && idx >= 0 && idx < 10) {
    char nb[8]; snprintf(nb, sizeof nb, "%d", idx + 1);
    float bw = text_width(nb, 20, 700, 0) + 22.0f;
    float bx = rtl ? x + w - 10.0f - bw : x + 10.0f;
    gfx_rrect(bx, y + 10.0f, bw, 34.0f, 8.0f, 0xCC09090Bu);
    gfx_ring(bx, y + 10.0f, bw, 34.0f, 8.0f, 1.0f, WHITE_A(48));
    text_draw(nb, bx + bw * 0.5f, y + 27.0f - text_line_height(20) * 0.5f, 20, 700, DS_TEXT_1, 0, 0, ALIGN_CENTER);
  }
}
