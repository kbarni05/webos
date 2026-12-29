/* Stremio Origin Design System (DS) — Neutral Apple TV / Infuse / MUBI foundation.
 *
 * Principles:
 *   1. Neutral obsidian/charcoal surfaces (#09090B / #111114 / #19191E) — zero purple fog.
 *   2. Artwork provides color; UI chrome stays quiet and high-contrast.
 *   3. Strict 8px spacing rhythm and single optical typography ramp.
 *   4. Single unified focus grammar (subtle lift + crisp 2.5px ring, zero stacked glows).
 *   5. Full 1920x1080 canvas usage — no cramped centered floating boxes. */
#ifndef SB_DS_H
#define SB_DS_H

#include <stdint.h>

/* ---- Neutral OLED Obsidian Optics 2.0 palette (0xAARRGGBB, ABL-safe peak #EAEAEF) ---- */
#define DS_BG              0xFF06070Au /* true OLED cinema canvas */
#define DS_BG_RGB          0x0006070Au
#define DS_SURFACE         0xFF111217u /* Tier 2: Matte Obsidian card/row */
#define DS_SURFACE_HOVER   0xFF1A1C24u
#define DS_SURFACE_ELEV    0xFF232630u
#define DS_HAIRLINE        0x1FFFFFFFu /* ~12% subtle hairline */
#define DS_HAIRLINE_STRONG 0x34FFFFFFu /* ~20% lifted hairline */
#define DS_FROST_TINT      0xB00A0C12u /* Tier 3: Obsidian Frost floating surface */
#define DS_FROST_TINT_SOLID 0xEB0E1016u /* solid fallback surface */
#define DS_FROST_RIM       0x26FFFFFFu /* ~15% whisper hairline */
#define DS_FROST_RIM_FOCUS 0x48FFFFFFu /* ~28% quiet lifted hairline */
#define DS_FROST_TOP       0x1AFFFFFFu /* ~10% subtle top-edge sheen */
#define DS_DIVIDER_SUBTLE  0x20FFFFFFu /* ~12.5% editorial hairline rule */
#define DS_FOCUS_RING      0xEAEAEAEFu /* OLED ABL-safe crisp focus perimeter (>= 3:1) */
#define DS_MODAL_SCRIM     0xBD040508u /* ~74% calm scrim isolating modals & overlays */
#define DS_TEXT_1          0xFFEAEAEFu /* ABL-safe primary ink (16.9:1 on DS_BG) */
#define DS_TEXT_BODY       0xE6E4E4ECu /* calm restful body ink */
#define DS_TEXT_2          0xFFAAB0BCu /* secondary metadata (8.2:1 — WCAG AAA) */
#define DS_TEXT_3          0xFF7D8391u /* quiet caption (5.2:1 — WCAG AA compliant) */
#define DS_OK              0xFF22C55Eu /* semantic success */
#define DS_WARN            0xFFF59E0Bu /* semantic warning */
#define DS_ERR             0xFFEF4444u /* semantic destructive */
#define DS_SHADOW_SOFT     0x72000000u /* grounded contact shadow */

/* ---- Shared motion & icon size tokens (ui-ux-pro-max) ---- */
#define DS_MOTION_FAST     0.16f
#define DS_MOTION_STD      0.24f
#define DS_ICON_SM         20.0f
#define DS_ICON_MD         24.0f
#define DS_ICON_LG         30.0f

/* ---- Strict 8px spacing grid ---- */
#define DS_S1  4.0f
#define DS_S2  8.0f
#define DS_S3  12.0f
#define DS_S4  16.0f
#define DS_S5  20.0f
#define DS_S6  24.0f
#define DS_S8  32.0f
#define DS_S10 40.0f
#define DS_S12 48.0f
#define DS_S16 64.0f

/* ---- Optical radii ---- */
#define DS_R_SM   8.0f
#define DS_R_MD   14.0f
#define DS_R_LG   18.0f
#define DS_R_PILL 999.0f

/* ---- Typography ramp (10-foot couch readability for 55-77" TVs at 3-4m) ---- */
#define DS_T_DISPLAY 68
#define DS_T_TITLE   42
#define DS_T_SECTION 29
#define DS_T_BODY    25
#define DS_T_CARD    22
#define DS_T_META    21
#define DS_T_MICRO   19

/* ---- Unified Obsidian Optics 2.0 components (implemented in src/ui/ds.c) ---- */
void  ds_surface(float x, float y, float w, float h, float r, int focused);
void  ds_frost_panel(float x, float y, float w, float h, float r, int focused);
void  ds_focus_ring(float x, float y, float w, float h, float r, float thickness);
void  ds_divider(float x, float y, float w);
void  ds_progress(float x, float y, float w, float h, float frac, uint32_t fillColor);
float ds_button(float x, float y, float h, const char *label, const char *icon,
                int primary, int focused, int rtl);
void  ds_section_title(const char *text, float x, float y, float maxW, int align);
void  ds_scrim_neutral_left(float w, float h, float maxAlpha, int rtl);
void  ds_scrim_neutral_top(float h, float maxAlpha);
void  ds_scrim_neutral_bot(float y, float h, float maxAlpha);

#endif
