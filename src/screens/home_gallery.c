/* Gallery Home layout module — calm slate showcase with clean metadata underneath every card. */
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

void home_gallery_veils(float a) {
  if (a <= 0.003f) return;
  const LayoutTokens *tok = home_tokens(LY_GALLERY);
  float m = 1.0f - 0.45f * btr_melt();
  int rtl = app_rtl();
  uint32_t base = tok->pageBg & 0x00ffffffu;
  uint32_t v0 = base | ((uint32_t)(255.0f * tok->scrimLeftAlpha * a * m) << 24);
  if (!rtl) gfx_rrect_h(0, 0, tok->scrimLeftW, SB_H, 0, v0, base);
  else gfx_rrect_h(SB_W - tok->scrimLeftW, 0, tok->scrimLeftW, SB_H, 0, base, v0);
  gfx_rrect_v(0, tok->scrimBotY, SB_W, SB_H - tok->scrimBotY, 0, base, base | ((uint32_t)(255.0f * tok->scrimBotAlpha * a) << 24));
  gfx_rrect_v(0, 0, SB_W, tok->scrimTopH, 0, BLACK_A((int)(255.0f * tok->scrimTopAlpha * a)), BLACK_A(0));
}

void home_gallery_hero(const HomeHostOps *ops, const HomeHeroData *h) {
  const LayoutTokens *tok = home_tokens(LY_GALLERY);
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float bot = ops->rows_top(ops->board) - 22.0f;
  FxRect box = fx_pad(fx_rect(0, 0, SB_W, bot), tok->heroPadX, 0, tok->heroPadX, 0);
  float x = fx_anchor_x(box, rtl), W = tok->heroMaxW;
  int chan = live_type(h->type), all = !strcmp(h->id, LIVE_ALL_ID), resume = h->it->cw && h->it->progress > 0;
  float pH = ops->play_h(25);
  FxRect cta = fx_take_bot(&box, pH, 18.0f);

  gfx_opacity_push(h->alpha);
  int dn = 0;
  const char *dd = !chan && !all ? ops->desc_fit_w(h->desc, W, 2, (int)tok->heroDescPx, 500, &dn) : "";
  FxRect descR = fx_take_bot(&box, dn ? dn * tok->heroDescLh : 0.0f, 0.0f);
  float castH = (!chan && !all && h->castLine && h->castLine[0]) ? text_line_height(21) + 8.0f : 0.0f;
  FxRect castR = fx_take_bot(&box, castH, 0.0f);
  FxRect factR = fx_take_bot(&box, 40.0f, 16.0f);
  float hBot = box.y + box.h;

  gfx_opacity_push(h->titleA);
  float top;
  if (all) { top = hBot - 92; livewall_word(x, top, 92, W, al); }
  else if (chan) {
    int nl = text_wrap_count(h->name, W, 2, 66, 800, -1.2f); if (nl < 1) nl = 1;
    top = hBot - nl * 70;
    text_draw_wrapped(h->name, x, top, W, 2, 66, 800, WHITE_A(255), -1.2f, al, 70);
  } else top = ops->head_draw(ops->board, x, hBot, tok->heroMaxLogoW, tok->heroMaxLogoH, 66, 2, 1.0f);

  if (chan || all) ops->chan_mark(h, x, top - 44, 0.95f, 0, 0);
  else {
    const char *tag = (h->vEp && h->vEp[0]) ? h->vEp : T("Featured");
    float tw = text_width(tag, 16, 800, 1.2f) + 26;
    float tx = rtl ? x - tw : x;
    gfx_rrect(tx, top - 36, tw, 28, 14, col_alpha(ACC | 0xff000000u, 0.92f));
    text_draw(tag, tx + tw * 0.5f, top - 36 + 14 - text_line_height(16) * 0.5f, 16, 800, ACC_FG, 1.2f, 0, ALIGN_CENTER);
    if (h->vLeft && h->vLeft[0])
      text_draw(h->vLeft, rtl ? tx - 14 : tx + tw + 14, top - 36 + 14 - text_line_height(18) * 0.5f, 18, 600, WHITE_A(205), 0.2f, W - tw - 16, al);
  }
  gfx_opacity_pop();

  gfx_opacity_push(h->metaA);
  float fw = ops->facts_draw(ops->board, h->mpL, x, factR.y, 25, WHITE_A(235), resume ? W - 260 : W, 1);
  if (resume) {
    float pw = 210, px0 = rtl ? x - fw - 24 - pw : x + fw + 24, py0 = factR.y + text_line_height(25) * 0.5f - 4;
    gfx_rrect(px0, py0, pw, 8, 4, WHITE_A(65));
    float fill = pw * clampf(h->it->progress, 0, 1);
    if (fill >= 1) gfx_rrect(rtl ? px0 + pw - fill : px0, py0, fill, 8, 4, col_mix(ACC, WHITE_A(255), 0.15f) | 0xff000000u);
  }
  if (castH > 0) {
    char cl[240]; snprintf(cl, sizeof cl, "%s: %s", T("Starring"), h->castLine);
    text_draw(cl, x, castR.y, 21, 500, WHITE_A(190), 0, W, al);
  }
  if (dn) text_draw_wrapped(dd, x, descR.y, W, dn, (int)tok->heroDescPx, 500, WHITE_A(236), 0, al, tok->heroDescLh);
  gfx_opacity_pop();

  if (!all) ops->hero_pill_row(ops->board, h->it, x, cta.y, 25, ACC | 0xff000000u, ACC_FG, T("Details"), h->titleA, al);
  gfx_opacity_pop();
}

void home_gallery_wide_card(const HomeHostOps *ops, const Item *it, const CardPrep *cp, float x, float y, float cw, float ch, int bold, uint32_t accent) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  char bu[512]; const char *art = (cp && cp->art[0]) ? cp->art : sb_bg_mid(it, bu, sizeof bu);
  GLuint t = art[0] && !img_shaped_failed(art, (int)cw, (int)ch, CARD_R, 1) ? img_get_shaped(art, (int)cw, (int)ch, CARD_R, 1) : 0;
  if (t) ph_picture(t, x, y, cw, ch, CARD_R, WHITE_A(255));
  else card_standin(it, x, y, cw, ch, CARD_R, 1, 0);
  if (cp && cp->left[0]) {
    float lw0 = text_width(cp->left, 19, 700, 0.2f) + 22, lh0 = 30, bx = rtl ? x + 12 : x + cw - 12 - lw0;
    gfx_rrect(bx, y + 12, lw0, lh0, lh0 * 0.5f, RGBA(10, 14, 22, 214));
    gfx_ring(bx, y + 12, lw0, lh0, lh0 * 0.5f, 1.0f, WHITE_A(44));
    text_draw(cp->left, bx + lw0 * 0.5f, y + 12 + lh0 * 0.5f - text_line_height(19) * 0.5f, 19, 700, WHITE_A(250), 0.2f, 0, ALIGN_CENTER);
  }
  if (it->progress > 0) {
    float bw = cw - 20.0f, pw = bw * clampf(it->progress, 0, 1);
    gfx_rrect(x + 10, y + ch - 15, bw, 7, 3.5f, WHITE_A(72));
    if (pw >= 1) gfx_rrect(rtl ? x + 10 + bw - pw : x + 10, y + ch - 15, pw, 7, 3.5f, col_mix(accent, WHITE_A(255), 0.15f) | 0xff000000u);
  }
  float tx = rtl ? x + cw : x, ty = y + ch + 10.0f;
  char titleLine[300], ep[24] = "";
  ops->ep_tag(it, ep, sizeof ep);
  if (ep[0]) snprintf(titleLine, sizeof titleLine, "%s  \xc2\xb7  %s", card_loc_name(it), ep);
  else snprintf(titleLine, sizeof titleLine, "%s", card_loc_name(it));
  text_draw(titleLine, tx, ty, 20, bold ? 700 : 600, bold ? WHITE_A(255) : WHITE_A(225), -0.2f, cw - 4, al);
  char sub[96] = "";
  if (cp && cp->left[0]) snprintf(sub, sizeof sub, "%s", cp->left);
  else if (it->metaLine[0]) snprintf(sub, sizeof sub, "%s", it->metaLine);
  if (sub[0]) text_draw(sub, tx, ty + 25.0f, 16, 500, WHITE_A(bold ? 190 : 140), 0.1f, cw - 4, al);
}

void home_gallery_poster_footer(const Item *it, float x, float y, float cw, float ch, int bold) {
  int rtl = app_rtl(), al = rtl ? ALIGN_RIGHT : ALIGN_LEFT;
  float tx = rtl ? x + cw : x, ty = y + ch + 10.0f;
  text_draw(card_loc_name(it), tx, ty, 20, bold ? 700 : 600, bold ? WHITE_A(255) : WHITE_A(225), -0.2f, cw - 4, al);
  if (it->metaLine[0]) text_draw(it->metaLine, tx, ty + 25.0f, 16, 500, WHITE_A(bold ? 190 : 140), 0.1f, cw - 4, al);
}
