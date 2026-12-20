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
#define DS_HAIRLINE        0x16FFFFFFu /* ~8.6% white */
#define DS_HAIRLINE_STRONG 0x2CFFFFFFu /* ~17% white */
#define DS_FOCUS_RING      0xEBFFFFFFu /* crisp ~92% white */
#define DS_TEXT_1          0xFFF4F4F5u /* primary ink */
#define DS_TEXT_2          0xFFA1A1AAu /* secondary metadata */
#define DS_TEXT_3          0xFF71717Au /* quiet caption */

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
