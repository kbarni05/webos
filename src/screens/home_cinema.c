/* Split Home layout module (stored ID "1") — Full-canvas 40/60 editorial split.
 * Left: calm borderless matte obsidian column (no box-in-box clutter).
 * Right: expansive unobstructed rounded artwork & trailer viewport.
 * Bottom: full-width 16:9 shelf strip. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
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
  /* Pure obsidian matte background — zero purple radial wash */
  gfx_rect(0, 0, SB_W, SB_H, col_alpha(DS_BG, 0.94f * a * m));
  ds_scrim_neutral_top(156.0f, 0.72f * a);
}

void home_cinema_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  SplitGeom sg = home_split_geom_at(SB_W, SB_H, ops->ci_base() - 28.0f, rtl);
  FxRect info = sg.info;
  float padX = 12.0f, padY = 28.0f;
  float ix = rtl ? info.x + info.w - padX : info.x + padX;
  float maxW = info.w - padX * 2.0f;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID);
  int resume = h->it->cw && h->it->progress > 0 && !chan && !all;

  gfx_opacity_push(h->alpha);

  /* Borderless editorial column directly on the neutral canvas (zero box soup!) */
  float curY = info.y + padY;
  const char *tag = (all || chan) ? T("LIVE") : (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : "";
  if (tag && tag[0]) {
    text_draw(tag, ix, curY, DS_T_MICRO, 700, (all || chan) ? RGB(0xe5, 0x39, 0x35) : DS_TEXT_3, 1.4f, maxW, al);
    curY += text_line_height(DS_T_MICRO) + 14.0f;
  }

  gfx_opacity_push(h->titleA);
  if (all) {
    livewall_word(ix, curY, 92, maxW, al);
    curY += 108.0f;
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 58, 700, -1.2f);
    if (nl < 1) nl = 1;
    text_draw_wrapped(h->name, ix, curY, maxW, 2, 58, 700, DS_TEXT_1, -1.2f, al, 64.0f);
    curY += nl * 64.0f + 16.0f;
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      gfx_image(lt, rtl ? ix - lw : ix, curY, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
      curY += lh + 20.0f;
    } else {
      int fpx = h->homeName > 1 ? 50 : 60;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 700, -1.3f);
      if (nl < 1) nl = 1;
      text_draw_wrapped(h->name, ix, curY, maxW, 2, fpx, 700, DS_TEXT_1, -1.3f, al, fpx * 1.06f);
      curY += nl * fpx * 1.06f + 16.0f;
    }
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  if (chan || all) {
    ops->chan_mark(h, ix, curY, 1.05f, 0, 0);
    curY += 56.0f;
  } else {
    float fw = ops->facts_draw(ops->board, h->mpL, ix, curY, 22, DS_TEXT_2, resume ? maxW - 220.0f : maxW, 1);
    if (resume) ds_progress(rtl ? ix - fw - 20.0f - 180.0f : ix + fw + 20.0f, curY + text_line_height(22) * 0.5f - 2.0f, 180.0f, 4.0f, h->it->progress, DS_TEXT_1);
    curY += text_line_height(22) + 20.0f;

    ds_divider(info.x + padX, curY, maxW);
    curY += 20.0f;

    if (h->castLine && h->castLine[0]) {
      char cl[240];
      snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
      text_draw(cl, ix, curY, 18, 400, DS_TEXT_3, 0, maxW, al);
      curY += text_line_height(18) + 16.0f;
    }

    float pH = ops->play_h(24);
    float availDesc = (info.y + info.h - padY - pH - 24.0f) - curY;
    int maxLines = (int)(availDesc / tok->heroDescLh);
    if (maxLines > 6) maxLines = 6;
    if (maxLines >= 1 && h->desc && h->desc[0]) {
      int dn = 0;
      const char *dd = ops->desc_fit_w(h->desc, maxW, maxLines, (int)tok->heroDescPx, 400, &dn);
      if (dn > 0) text_draw_wrapped(dd, ix, curY, maxW, dn, (int)tok->heroDescPx, 400, DS_TEXT_1, 0, al, tok->heroDescLh);
    }
  }
  gfx_opacity_pop();

  if (!all) {
    float pH = ops->play_h(24);
    float pY = info.y + info.h - padY - pH;
    ops->hero_pill_row(ops->board, h->it, ix, pY, 24, WHITE_A(245), 0xFF0C0C0Eu, T("Details"), h->titleA, al);
  }

  gfx_opacity_pop();
}

void home_cinema_card_words(const HomeHostOps *ops, int shape, int idx, const Item *it, float x, float y, float w, float h) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float pad = 16, sx = rtl ? x + w - pad : x + pad;
  gfx_rrect_v(x, y + h * 0.40f, w, h * 0.60f, 14.0f, BLACK_A(0), BLACK_A(225));
  char lu[512]; sb_logo_of(it, lu, sizeof lu);
  float lw, lh; GLuint lt;
  if (lu[0] && !img_failed(lu) && ops->logo_fit(lu, w * 0.54f, h * 0.30f, &lw, &lh, &lt))
    gfx_image(lt, rtl ? sx - lw : sx, y + h - pad - lh, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
  else
    text_draw(card_loc_name(it), sx, y + h - pad - text_line_height(22), 22, 600, DS_TEXT_1, -0.3f, w - 2 * pad, al);
  if (shape && idx >= 0 && idx < 10) {
    char nb[8]; snprintf(nb, sizeof nb, "%d", idx + 1);
    float bw = text_width(nb, 15, 700, 0) + 18.0f;
    float bx = rtl ? x + w - 10.0f - bw : x + 10.0f;
    gfx_rrect(bx, y + 10.0f, bw, 26.0f, 6.0f, 0xD009090Bu);
    text_draw(nb, bx + bw * 0.5f, y + 23.0f - text_line_height(15) * 0.5f, 15, 700, DS_TEXT_1, 0, 0, ALIGN_CENTER);
  }
}
