/* Split Home layout module (stored ID "1") — 41/59 dual-pane editorial magazine split.
 * Left pane: crisp frosted dark editorial card (zero muddy gradient over faces).
 * Right pane: unobstructed rounded widescreen artwork / background trailer viewport.
 * Bottom strip: sleek 16:9 widescreen shelf gliding smoothly across rows. */
#include "screens/home_layouts.h"
#include "core/i18n.h"
#include "core/live.h"
#include "screens/btrailer.h"
#include "ui/gfx.h"
#include "ui/img.h"
#include "ui/livewall.h"
#include "ui/shared.h"
#include "ui/text.h"
#include <stdio.h>
#include <string.h>

void home_cinema_veils(float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  uint32_t pg = tok->pageBg & 0x00ffffffu;
  float m = 1.0f - 0.25f * btr_melt();
  /* Deep ambient backdrop wash so the split panes pop with architectural clarity */
  gfx_rect(0, 0, SB_W, SB_H, pg | ((uint32_t)(216.0f * a * m) << 24));
  gfx_alpha_tex(gfx_radial_tex(), SB_W * 0.72f - 900.0f, -200.0f, 1800.0f, 1200.0f,
                col_alpha(ACC | 0xff000000u, 0.14f * a));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, pg, pg | ((uint32_t)(248.0f * a) << 24));
}

void home_cinema_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_CINEMA);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  SplitGeom sg = home_split_geom_at(SB_W, SB_H, ops->ci_base() - 28.0f, rtl);
  FxRect info = sg.info;
  float padX = 38.0f, padY = 34.0f;
  float ix = rtl ? info.x + info.w - padX : info.x + padX;
  float maxW = info.w - padX * 2.0f;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID);
  int resume = h->it->cw && h->it->progress > 0 && !chan && !all;

  gfx_opacity_push(h->alpha);

  /* Calm frosted editorial column card (left in LTR, right in RTL) with optical top sheen */
  gfx_shadow(info.x, info.y + 12.0f, info.w, info.h, tok->panelRadius, 36.0f, BLACK_A(145));
  gfx_rrect(info.x, info.y, info.w, info.h, tok->panelRadius, col_alpha(tok->pageBg, 0.90f));
  gfx_rrect_v(info.x, info.y, info.w, info.h * 0.36f, tok->panelRadius, WHITE_A(20), WHITE_A(0));
  gfx_rrect_h(info.x + tok->panelRadius * 0.6f, info.y + 1.0f, info.w - tok->panelRadius * 1.2f, 1.6f, 0.8f, WHITE_A(70), WHITE_A(14));
  gfx_ring(info.x, info.y, info.w, info.h, tok->panelRadius, 1.35f, WHITE_A(44));

  /* Thin vertical accent stripe along leading inner edge */
  float barX = rtl ? info.x + info.w - 4.5f : info.x + 1.0f;
  gfx_rrect(barX, info.y + 42.0f, 3.5f, 110.0f, 2.0f, col_alpha(ACC | 0xff000000u, 0.90f));

  /* Top row: eyebrow pill */
  float curY = info.y + padY;
  const char *tag = all ? T("LIVE") : chan ? T("LIVE") : (h->vEp && h->vEp[0]) ? h->vEp : (h->kick && h->kick[0]) ? h->kick : T("Featured");
  float tw = text_width(tag, 15, 800, 1.5f) + 28.0f;
  float tx0 = rtl ? ix - tw : ix;
  gfx_rrect(tx0, curY, tw, 30.0f, 15.0f, chan || all ? RGBA(0xd8, 0x32, 0x3c, 225) : col_alpha(ACC | 0xff000000u, 0.24f));
  gfx_ring(tx0, curY, tw, 30.0f, 15.0f, 1.0f, chan || all ? RGBA(0xff, 0x6b, 0x6b, 140) : col_alpha(ACC | 0xff000000u, 0.65f));
  text_draw(tag, tx0 + tw * 0.5f, curY + 15.0f - text_line_height(15) * 0.5f, 15, 800, WHITE_A(250), 1.5f, 0, ALIGN_CENTER);
  if (h->vLeft && h->vLeft[0] && !chan && !all) {
    text_draw(h->vLeft, rtl ? tx0 - 14.0f : tx0 + tw + 14.0f, curY + 15.0f - text_line_height(17) * 0.5f,
              17, 600, WHITE_A(192), 0.2f, maxW - tw - 18.0f, al);
  }
  curY += 52.0f;

  /* Logo or bold editorial display title */
  gfx_opacity_push(h->titleA);
  if (all) {
    livewall_word(ix, curY, 92, maxW, al);
    curY += 108.0f;
  } else if (chan) {
    int nl = text_wrap_count(h->name, maxW, 2, 64, 800, -1.2f);
    if (nl < 1) nl = 1;
    text_draw_wrapped(h->name, ix, curY, maxW, 2, 64, 800, WHITE_A(255), -1.2f, al, 68.0f);
    curY += nl * 68.0f + 14.0f;
  } else {
    float lw = 0, lh = 0; GLuint lt = 0;
    if (h->logo && h->logo[0] && ops->logo_fit(h->logo, tok->heroMaxLogoW, tok->heroMaxLogoH, &lw, &lh, &lt)) {
      gfx_image(lt, rtl ? ix - lw : ix, curY, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
      curY += lh + 20.0f;
    } else {
      int fpx = h->homeName > 1 ? 52 : 64;
      int nl = text_wrap_count(h->name, maxW, 2, fpx, 800, -1.3f);
      if (nl < 1) nl = 1;
      text_draw_wrapped(h->name, ix, curY, maxW, 2, fpx, 800, WHITE_A(255), -1.3f, al, fpx * 1.06f);
      curY += nl * fpx * 1.06f + 16.0f;
    }
  }
  gfx_opacity_pop();

  /* Fact line + optional progress bar */
  gfx_opacity_push(h->metaA);
  if (chan || all) {
    ops->chan_mark(h, ix, curY, 1.05f, 0, 0);
    curY += 56.0f;
  } else {
    float fw = ops->facts_draw(ops->board, h->mpL, ix, curY, 24, WHITE_A(232), resume ? maxW - 220.0f : maxW, 1);
    if (resume) ops->progress_draw(rtl ? ix - fw - 20.0f : ix + fw + 20.0f, curY + text_line_height(24) * 0.5f - 3.0f, 180.0f, h->it->progress, 1.0f);
    curY += text_line_height(24) + 18.0f;

    /* Soft hairline divider */
    gfx_rect(info.x + padX, curY, maxW, 1.0f, WHITE_A(26));
    curY += 18.0f;

    if (h->castLine && h->castLine[0]) {
      char cl[240];
      snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
      text_draw(cl, ix, curY, 19, 500, WHITE_A(196), 0, maxW, al);
      curY += text_line_height(19) + 14.0f;
    }

    float pH = ops->play_h(24);
    float availDesc = (info.y + info.h - padY - pH - 22.0f) - curY;
    int maxLines = (int)(availDesc / tok->heroDescLh);
    if (maxLines > 5) maxLines = 5;
    if (maxLines >= 1 && h->desc && h->desc[0]) {
      int dn = 0;
      const char *dd = ops->desc_fit_w(h->desc, maxW, maxLines, (int)tok->heroDescPx, 500, &dn);
      if (dn > 0) text_draw_wrapped(dd, ix, curY, maxW, dn, (int)tok->heroDescPx, 500, WHITE_A(226), 0, al, tok->heroDescLh);
    }
  }
  gfx_opacity_pop();

  /* Bottom-pinned CTA pill row inside the editorial pane */
  if (!all) {
    float pH = ops->play_h(24);
    float pY = info.y + info.h - padY - pH;
    ops->hero_pill_row(ops->board, h->it, ix, pY, 24, WHITE_A(250), RGBA(14, 15, 22, 255), T("Details"), h->titleA, al);
  }

  gfx_opacity_pop();
}

void home_cinema_card_words(const HomeHostOps *ops, int shape, int idx, const Item *it, float x, float y, float w, float h) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float pad = 16, sx = rtl ? x + w - pad : x + pad;
  gfx_rrect_v(x, y + h * 0.36f, w, h * 0.64f, 16.0f, BLACK_A(0), BLACK_A(232));
  char lu[512]; sb_logo_of(it, lu, sizeof lu);
  float lw, lh; GLuint lt;
  if (lu[0] && !img_failed(lu) && ops->logo_fit(lu, w * 0.56f, h * 0.32f, &lw, &lh, &lt))
    gfx_image(lt, rtl ? sx - lw : sx, y + h - pad - lh, lw, lh, 0, WHITE_A(255), 0, 0, 1, 1);
  else
    text_draw(card_loc_name(it), sx, y + h - pad - text_line_height(24), 24, 800, WHITE_A(255), -0.4f, w - 2 * pad, al);
  if (shape && idx >= 0 && idx < 10) {
    char nb[8]; snprintf(nb, sizeof nb, "%d", idx + 1);
    float bw = text_width(nb, 18, 900, 0) + 20.0f;
    float bx = rtl ? x + w - 12.0f - bw : x + 12.0f;
    gfx_rrect(bx, y + 12.0f, bw, 30.0f, 15.0f, col_alpha(ACC | 0xff000000u, 0.94f));
    text_draw(nb, bx + bw * 0.5f, y + 27.0f - text_line_height(18) * 0.5f, 18, 900, ACC_FG, 0, 0, ALIGN_CENTER);
  }
}
