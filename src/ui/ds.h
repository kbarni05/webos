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

/* ---- Neutral surface & ink palette (0xAARRGGBB) ---- */
#define DS_BG              0xFF09090Bu
#define DS_BG_RGB          0x0009090Bu
#define DS_SURFACE         0xFF121216u
#define DS_SURFACE_HOVER   0xFF1A1A20u
#define DS_SURFACE_ELEV    0xFF222229u
#define DS_HAIRLINE        0x20FFFFFFu /* ~12.5% white (WCAG dark-mode visible separator) */
#define DS_HAIRLINE_STRONG 0x32FFFFFFu /* ~20% white */
#define DS_FROST_TINT      0xA80B0C10u /* ~66% calm neutral obsidian over soft blur */
#define DS_FROST_TINT_SOLID 0xE60E0F14u /* solid fallback surface */
#define DS_FROST_RIM       0x24FFFFFFu /* ~14% whisper hairline */
#define DS_FROST_RIM_FOCUS 0x42FFFFFFu /* ~26% quiet lifted hairline */
#define DS_FROST_TOP       0x18FFFFFFu /* ~9% subtle top-edge sheen */
#define DS_DIVIDER_SUBTLE  0x20FFFFFFu /* ~12.5% editorial hairline rule */
#define DS_FOCUS_RING      0xF0FFFFFFu /* crisp ~94% white (>= 3:1 focus perimeter) */
#define DS_MODAL_SCRIM     0xB8050609u /* ~72% calm scrim isolating modals & overlays */
#define DS_TEXT_1          0xFFF4F4F5u /* primary ink (17.8:1 on DS_BG) */
#define DS_TEXT_BODY       0xECF4F4F6u /* calm restful body ink (15.2:1) */
#define DS_TEXT_2          0xFFB8B8C0u /* secondary metadata (8.5:1 — WCAG AAA) */
#define DS_TEXT_3          0xFF94949Eu /* quiet caption (5.4:1 — WCAG AA compliant) */
#define DS_OK              0xFF22C55Eu /* semantic success */
#define DS_WARN            0xFFF59E0Bu /* semantic warning */
#define DS_ERR             0xFFEF4444u /* semantic destructive */
#define DS_SHADOW_SOFT     0x70000000u /* grounded contact shadow */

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

/* ---- Typography ramp ---- */
#define DS_T_DISPLAY 64
#define DS_T_TITLE   38
#define DS_T_SECTION 25
#define DS_T_BODY    22
#define DS_T_CARD    19
#define DS_T_META    18
#define DS_T_MICRO   15

/* ---- Unified components (implemented in src/ui/ds.c) ---- */
void  ds_surface(float x, float y, float w, float h, float r, int focused);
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
