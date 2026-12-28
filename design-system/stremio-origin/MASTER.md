# Stremio Origin 2.0 — Obsidian Optics Design System (1920×1080 TV)

Native C11 + GLES2 + SDL2 + Clay v0.14 design specification for LG webOS 10-foot living-room television UI.

## 1. Philosophy: Quiet Luxury OLED Cinema
- **Artwork leads, chrome recedes:** Neutral true-black OLED canvas (`#06070A`) with zero artificial purple fog. Vibrant color lives exclusively in cinema artwork, semantic indicators, and subtle focal edge light.
- **OLED ABL-Safe Contrast:** Primary text & focus rings peak at `#EAEAEF` (never harsh `#FFFFFF` blocks) to prevent Automatic Brightness Limiter dimming and eye fatigue in darkened living rooms.
- **Strictly 3 Material Tiers:**
  1. **Canvas (`DS_BG`):** `#06070A` true OLED black, with neutral directional scrims over 16:9 artwork.
  2. **Matte Obsidian (`DS_SURFACE` / `DS_SURFACE_HOVER` / `DS_SURFACE_ELEV`):** `#111217` / `#1A1C24` / `#232630` for cards, list rows, and inline controls via single-pass `P_GLASS_UI`.
  3. **Obsidian Frost (`DS_FROST_TINT`):** `#B00A0C12` over shared Dual-Kawase blur pyramid (`480×270 -> 240×135`) reserved strictly for floating top navigation, modal drawers, and side sheets.

## 2. Color & Semantic Tokens (`src/ui/ds.h`)
| Token | Value (ARGB) | Role | Contrast on `#06070A` |
|---|---|---|---|
| `DS_BG` | `0xFF06070A` | OLED canvas | — |
| `DS_SURFACE` | `0xFF111217` | Resting matte card/row | — |
| `DS_SURFACE_HOVER` | `0xFF1A1C24` | Focused surface | — |
| `DS_SURFACE_ELEV` | `0xFF232630` | Elevated chip / secondary button | — |
| `DS_FROST_TINT` | `0xB00A0C12` | Frosted overlay tint | — |
| `DS_FOCUS_RING` | `0xEAEAEAEF` | Unified 2.5px D-pad focus ring | 16.9:1 |
| `DS_TEXT_1` | `0xFFEAEAEF` | Primary ink (ABL-safe) | 16.9:1 |
| `DS_TEXT_2` | `0xFFAAB0BC` | Metadata / subtitles | 8.2:1 (AAA) |
| `DS_TEXT_3` | `0xFF7D8391` | Quiet captions / timestamps | 5.2:1 (AA) |
| `DS_OK` | `0xFF22C55E` | Instant / Cached / Watched | — |
| `DS_WARN` | `0xFFF59E0B` | HDR / DV / Caution | — |
| `DS_ERR` | `0xFFEF4444` | Incompatible / Error / LIVE | — |

## 3. Typography Scale (Variable Font + Optical Size `opsz = px`)
- **Primary Latin/Hungarian:** Open Sans / Inter variable font with dynamic `opsz` wired to layout pixel size.
- **Display Hero:** `DS_T_DISPLAY = 64px` (700)
- **Screen / Detail Title:** `DS_T_TITLE = 38px` (700)
- **Shelf / Section Header:** `DS_T_SECTION = 25px` (600)
- **Body / Synopsis:** `DS_T_BODY = 22px` (400–500)
- **Card Title / Row Label:** `DS_T_CARD = 19px` (600)
- **Metadata / Pill Label:** `DS_T_META = 18px` (600)
- **Micro Badge (`4K`, `HDR`, `IMDb`):** `DS_T_MICRO = 15px` (700)

## 4. Spacing Grid & 10-Foot Safe Area
- **Layout space:** `1920 × 1080` logical units (`SB_W × SB_H`), strict `8px` spacing multiples (`DS_S1=4` through `DS_S16=64`).
- **TV Overscan Safe Margin:** `64px` horizontal (`56px` compact), `40px` vertical floor, `64px` slim Obsidian Frost top bar.
- **Radii:** `DS_R_SM = 8px` (badges), `DS_R_MD = 14px` (cards/buttons), `DS_R_LG = 18px` (panels/sheets), `DS_R_PILL = 999px` (pills).

## 5. Motion & Focus Grammar (`src/core/anim.h`)
- **Single Unified Focus Treatment:** Subtle `1.04×` scale lift + crisp `2.5px` `DS_FOCUS_RING` + grounded contact shadow. Zero stacked neon halos.
- **Analytical Springs:** `Spring1` / `Spring2` / `SpringRect` (`omega=18..22, zeta=0.85..0.95`) respecting `motion_factor()` (`Full`, `Calm`, `Fast`, `Off`).
- **60 FPS Budget (LG webOS ARMv7 / Mali-400/G31):**
  - Indexed quad batcher (`MAX_QUADS=4096`, 4 vertices/quad) + dirty GL state cache.
  - 0-FBO CPU-blurred 16×9 Ambient Glow during playback.
  - 1-quad GPU `P_SHIMMER` placeholders & 1-pass `P_GLASS_UI` panels.
  - Zero mid-frame FBO switches during playback; backdrop & glass FBOs freed automatically while video plays fullscreen.
