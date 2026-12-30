# Changelog (recent releases)

## v2.0.8 — Zero Double-Start on Resume ("Folytatás") & Bulletproof Smart Forced Subtitles
- **Atomic Resume Playback — Zero Double-Start (`src/core/video.h`, `src/platform/webos/video_webos.c`, `src/platform/mac/video_mac.c`, `src/screens/player.c`):**
  - Pre-resolved the exact resume timestamp (Trakt or Stremio library + `resumeBackSec`) inside `start_video()` **before** `video_load()`, `hls_conv_start()`, or `mkv_open()` runs, so Continue Watching ("Folytatás"), local HLS (`all.ts?t=<sec>` / `index.m3u8`), reconnects, and the MKV subtitle reader all begin at the saved offset immediately instead of playing `0:00` first.
  - Added `video_load_at()`, `video_load_timed_at()`, and immediate `video_seek_now()` (zero 350ms scrub debounce): on webOS, initial resume loads start muted (`setVolume: 0` in `on_load`), apply `auto_audio()` immediately on `sourceInfo` **before** issuing `seek_now(resume.at)` on `loadCompleted`, keep the loading art opaque (`video_live() == 0`, `video_settling() == 1`) until `seekDone` / position lands (retaining `lastSeekTarget` for fast 250ms 107/108 seek retries and guarding against short `#102 wrong_file()` error clips), then smoothly unmute (`150ms`) and reveal playback **once** directly at the resumed frame.
  - Fixed a Home Continue Watching background-trailer handover race where deferring `video_load()` left the trailer decoder live (`video_live() == 1`), causing `try_resume()` and `P.live` to fire early on the trailer before the actual movie loaded; raised MKV header `probeDefer` from `2.0s` to `3.5s` and guarded `dts_tick()` against late non-Profile-5 DV restarts once direct playback starts.
- **Smart Forced Subtitles End-to-End Fix (`src/core/mkvsubs.c`, `src/core/mkvpeek.c`, `src/core/subs.c`, `src/core/forcedsubs.c`, `src/screens/player.c`, `tests/forced/test_forced.c`, `tests/mkvpeek/test_mkvpeek.c`):**
  - Fixed RFC 9559 Matroska `LanguageBCP47` / `LanguageIETF` (`0x22B59D`) parsing in both `mkvsubs.c` and `mkvpeek.c`: modern `mkvmerge` releases omit legacy `Language` (`0x22B59C`) and write only `LanguageIETF` (e.g. `"hu"` / `"hu-HU"`), which was previously ignored because `t->lang` defaulted to `"eng"` — mislabeling both Hungarian audio tracks and Hungarian forced subtitle tracks as English.
  - Updated `aud_list()` and `load_emb_tracks()` to trust authoritative MKV header languages (including mapping playable tracks when 2025 LG TVs omit DTS/TrueHD from `audioTrackInfo`) over webOS's stale `"eng"`/`"und"` defaults.
  - Fixed `auto_sub_()` to infer embedded subtitle languages via `track_lang_hint()` (including whole-word `[HU]`/`HUN` tags), wait for `picsubs_known()` when a Blu-ray PGS/VobSub forced track is the match alongside another text track, respect `Forced only` / Smart forced mode over stale `showPrefs`, and re-evaluate immediately in both Smart (`0`) and Forced (`2`) modes once MKV tracks or HLS-converted audio tracks settle (`P.autoAudDone = 1`).
  - Split per-language caps in `subs.c` (`on_list` & `list_parse`) into separate normal (`12`) and forced (`8`) quotas so external forced subtitles from OpenSubtitles / SubDL / SuperSubtitles are never dropped behind 12 full subtitles, populated `label` fallbacks, and added `foreignPartsOnly` / `SubForeignPartsOnly` / query-string `?forced=1` and `hunforced`/`huforced` detection.

## v2.0.7 — Playback Reliability, Smart Forced Subtitles, High-Contrast Player OSD & Studio Hubs
- **Single-Start Playback Fix (`src/screens/player.c`, `src/platform/webos/video_webos.c`, `src/screens/streams.c`, `src/screens/detail.c`):**
  - Eliminated double-start launches on Dolby Vision WEB-DL / DTS / TrueHD MKVs by expanding DV/DTS/MKV-head defer detection across title, filename, and URL, deferring `mkv_tap_expect()` until `video_load()` actually fires (fixing a relay-tap deadlock), guarding late non-P5 DV restarts once live, and adding a duplicate-launch guard.
  - Skipped redundant webOS Luna `selectTrack` calls when track 0 is already active, ran `auto_audio()` immediately on `sourceInfo`, and disarmed hold timers in Streams and Detail on launch.
- **Smart Forced Subtitles Fix (`src/core/forcedsubs.c`, `src/screens/player.c`, `src/platform/webos/video_webos.c`, `tests/forced/test_forced.c`):**
  - Added Hungarian `Ő`/`ő` and `Ű`/`ű` folding plus Hungarian forced-track patterns (`idegen nyelvű`, `idegen felirat`, `táblák és dalok`, `kötelező`) and URL/ID inspection.
  - Fixed `auto_sub_()` so an English SRT no longer blocks a Hungarian PGS/VobSub forced subtitle, fixed `cur_audio_lang()` for `und` / skipped-DTS / converted streams, delayed `audWaitAt` until playback is live, and re-evaluated subtitles once MKV embedded track metadata loads.
- **Distinct Player OSD Controls & Info Panel Tab Fix (`src/screens/player.c`, `src/ui/prompts.c`, `src/screens/xray_tv.c`):**
  - Elevated resting player OSD buttons to clearly separated matte obsidian discs (`RGBA(34, 37, 47, 236)`) with luminous `1.4px` rims (`WHITE_A(92)`), grounded drop shadows, and subtle active-state indicator dots, paired with matching high-contrast info chips, seek pills, and credits/next-up prompts.
  - Fixed the Player Info / X-Ray tab-switch bug by animating `tabX` and `tabW` synchronously (clamped cleanly inside the tab bar so the pill never overshoots onto the close button), adding `Ch+/Ch-` quick tab cycling, preventing focus traps on Stream/empty tabs, clearing stale per-tab hitboxes, fixing pointer tab hover, and stripping leftover purple/sheen artifacts.
- **Working Studio/Platform Hubs & Expanded Catalog Variety (`src/core/studio_curated.h`, `src/screens/similar.c`, `src/core/discgenre.h`, `src/screens/board.c`, `src/screens/search.c`, `assets/i18n/hu.v200.json`):**
  - Rebuilt Studio & Streaming Platform hubs (`A24`, `Apple TV+`, `HBO`, `Max`, `Netflix`, `Disney+`, `Prime Video`, `Paramount+`, `Hulu`, `FX`, `AMC`, `Studio Ghibli`, `Pixar`, `Marvel Studios`, `Neon`, `Blumhouse`, `MUBI`, `Criterion`, `DreamWorks`, `Warner Bros`, `Universal`, `Sony Pictures`, `Searchlight Pictures`, `Lucasfilm`) with a 3-tier loader (TMDB hybrid movie+TV → installed addon catalog → Cinemeta-verified curated IMDb roster) so hubs load instantly with `Popular / Top rated / Newest` sorting even with zero TMDB API key.
  - Added a direct **Studios** button & **Studios & Platforms** tab inside Discover, expanded curated genre collections from 14 to **20** (`History`, `War`, `Biography`, `Music`, `Western`, `Sport`), expanded Search quick chips to **14** hubs with a persistent **Studios** toggle beside recent history, fixed an off-by-one focus bug on Discover's filter rail, and completed Hungarian translations (`0 missing`).

## v2.0.6 — Native TV Typography & Zero-Slop Subtractive Refinement
- **Living-Room Typefaces (`assets/fonts/AlbertSans.ttf`, `assets/fonts/GolosText.ttf`, `src/ui/text.c`, `src/main.c`, `src/screens/settings.c`, `src/screens/board.c`):**
  - Replaced `IBM Plex Sans` with **Albert Sans** (`AlbertSans.ttf`, variable OFL `wght 100–900`) as the default UI font — clean geometric-humanist streaming-OS proportions with razor-sharp Hungarian diacritics (`ő`, `ű`, `á`, `é`) and automatic pan-European (`SourceSans3`) glyph fallback for Cyrillic & Greek.
  - Added **Golos Text** (`GolosText.ttf`) as a live selectable hardware-OS neo-grotesque option alongside `Source Sans 3`, `Open Sans`, and `IBM Plex Sans`.
- **Anti-Slop Subtractive Surface Pass (`src/core/app.c`, `src/ui/glass.c`, `src/core/update.c`, `src/ui/widgets.c`, `src/screens/home_classic.c`, `src/screens/home_spatial.c`, `src/screens/lib.c`):**
  - Stripped plastic top-half white sheen gradients, wandering rim glints, periodic update-pill glare sweeps, artificial OLED background washes, and double outer focus halos across TopNav, glass panels, CTAs, and poster cards.
  - Defaulted `heroGreeting` to `off` (moving `Ends at HH:MM` cleanly inline onto the Hero metadata row, keeping unboxed inline Continue Watching status), and replaced the boxed Hero metadata capsule with a pure borderless editorial row (`[16+]  Released · ★ 8.0 · EN`).
  - Converted toggle switches (`lglass_switch`) from bright green to calm monochrome alabaster/obsidian.
- **Zero-Box Detail, Clean Streams, Quiet Settings & Calm Player (`src/screens/detail.c`, `src/screens/streams.c`, `src/screens/settings.c`, `src/screens/player.c`):**
  - **Detail:** Removed all inner boxes (`Original provider` and `Content advisory` now sit cleanly borderless directly on the frosted sheet), softened the Cast & Crew floor, and returned bottom-right `Reviews` / `Episodes` to airy bare text.
  - **Streams:** Deleted vertical left stripe bars, file-size mini pills, unfocused row borders, artificial edge vignette, and neon mint MKV headings for pure scannable typography.
  - **Settings:** Deleted left sidebar indicator bars, split header tint washes, redundant row dividers, dot-paginator bars under values, purple About icon shadow, sweeping preview glows, and neon tracker-card borders.
  - **Player:** Removed breathing violet/accent radial glow blobs from the loading screen, stripped colored drop shadows/sheens/halo rings from the Parents Guide startup banner, and toned `Private Viewing` and buffering dots down to quiet alabaster/amber.

## v2.0.5 — Flagship Living-Room Visual Craft & Cohesion Pass
- **Top Bar & Studio Depth (`src/core/app.c`):**
  - Removed leftover cyan prism bevel bounce, warm bottom caustic wash, and radial glare hotspot from the focused TopNav lens pill, replacing them with a serene frosted alabaster lens, calmer glass tinting, and crisp active-tab framing.
  - Added a subtle neutral top-down OLED studio tonal gradient behind Settings and Search when `menuGlow` is `off` for quiet room depth without neon fog.
- **Home Hero & Poster Cards (`src/ui/widgets.c`, `src/screens/home_classic.c`, `src/screens/home_spatial.c`, `src/screens/lib.c`):**
  - Unified the Home hero metadata badges (`16+ | ● Released | ★ 8.0 | EN`) into a single sleek matte-obsidian segmented capsule with `1px` vertical hairline dividers instead of 4 competing boxes.
  - Upgraded poster cards across Home, Discover, and Library with subtle physical cinema-print top sheen + `1px` edge hairlines (so dark posters stay crisp against OLED black), full-pill corner rating badges, and an Apple TV+ double-depth focus frame (`2px` dark inner contrast matte + `2.6px` offset outer alabaster halo).
  - Refined Home CTA pills and frosted glass panels with quiet top specular hairlines and crisp offset focus rings.
- **Detail Screen (`src/screens/detail.c`):**
  - Eliminated heavy box-in-box nesting by turning Cast & Crew into a seamless full-panel-width recessed footer zone separated by a single `1px` architectural divider, softening the Original Provider strip to a quiet recessed tonal surface, rounding the Content Advisory bar into a calm pill, and grounding the bottom-right `Reviews` / `Episodes` discovery hint inside a floating matte capsule.
- **Stream Picker (`src/screens/streams.c`):**
  - Added a `110px` atmospheric leading-edge feather vignette, elevated resting **Play best** CTA with a crisp alabaster play disc, `3.5px` leading accent bars on cached/preferred rows, right-aligned tabular file-size pills, subtle unfocused row hairlines, and a `64px` bottom scroll fade.
- **Settings (`src/screens/settings.c`):**
  - Upgraded sidebar group titles to crisp uppercase tracked eyebrows (`19px`, `1.6px` tracking), added a `4px × 32px` leading vertical indicator pill on the active sidebar category while editing rows, added subtle pinned header framing, quiet `1px` unfocused row dividers (auto-suppressed around focused rows and sub-settings), and subtle trailing chevrons (`›`) on multi-choice picker rows.

## v2.0.4 — True 10-Foot Couch-Distance Readability Pass (LG OLED TV Scale)
- **Home & Cards (`src/screens/home_tokens.c`, `src/screens/home_classic.c`, `src/screens/home_spatial.c`, `src/screens/home_cinema.c`, `src/screens/home_marquee.c`, `src/screens/home_gallery.c`, `src/screens/board.c`, `src/ui/widgets.c`, `src/ui/ds.h`):**
  - Scaled every Home HUD and card element for effortless 3–4 m couch legibility without clipping: eyebrow capsule `16px/34px → 22px/44px` (`st_clock` 20px), hero metadata `24–25px → 29px`, status/cert/rating/lang chips `15–16px/30px → 21px/38px`, cast line `19px → 24px`, synopsis `22–24px → 27px/37px lh`, hero CTAs `52px/22px → 60px/25px`, shelf headers `30–31px → 34px`, poster corner rating pills `15px/25px → 20px/34px`, and card labels/badges (`25–26px → 27–28px`, remaining-time pills `22px → 24px`).
  - Tuned Classic vertical layout (`rowsTop = 562`, `276×414` posters) so the full enlarged hero and poster shelf fit cleanly inside `1920×1080` with 30px bottom clearance, and raised typography across Split, Spatial, Compact, and Editorial presets.
- **Detail Screen (`src/screens/detail.c`):**
  - Expanded left frosted panel from `944px → 1020px` (`PAN_IN = 944px`, 5× `168px` cast columns) and scaled age tag (`18 → 22px`), metadata (`24 → 27px`), provider sub-card (`14/20/15px → 18/24/19px`, `44px` official icons), ratings (`24–25px → 27–28px`, `66×32` IMDb badge), synopsis (`26/37 → 29/41`), content advisory pill (`19px/44h → 23px/50h`), facts (`21 → 24px`), action pills (`24/21px → 26/24px`, `BD = 68px`), cast names/roles (`20/17px → 23/20px`), and episode cards (`31/24/28px → 33/26/29px`).
- **Stream Picker (`src/screens/streams.c`):**
  - Widened drawer from `980px → 1060px` with larger eyebrow/title/subtitle (`22/34/22px → 26/38/25px`), `56px` addon chips (`25px`), `90px` Play Best CTA (`27px/22px`), `56px` sort/filter pills (`23px`), `20px` count strip, `24px` group headers, `22px` spec line + `24px` tabular file size, and `28px/24px` stream titles/descriptions.
- **Settings (`src/screens/settings.c`), Search (`src/screens/search.c`) & Player (`src/screens/player.c`):**
  - Widened Settings to a symmetric `1728px` grid (`WX = 96`, `CATW = 540`, `PNW = 1152`) with `25px` group labels, `31px / 72px` category rows, `42px` panel title, `26px` live description, `22px` section headers, `31px / 29px / 76px` setting rows, `122px` tracker cards (`29/22px`), and `31px / 76px` choice picker rows.
  - Scaled Search query text (`32 → 36px`), OSK keys (`28 → 32px`), hint/chips (`24 → 28/27px`), and result card titles (`25 → 28px`, `SPITCH = 434`).
  - Scaled Player seekbar timestamps (`25 → 28px`), top-right `Ends at` / Sleep / A-B / Private Viewing lines (`18–20px → 23–25px`), info chips (`24px/46h → 26px/52h`), metadata (`25 → 28px`), transport tooltips (`24 → 27px`), buffering/post-credits pills, and Quick Settings / Audio / Episode tray items (`25/21px → 28/24px`).

## v2.0.3 — Grounded Hero Containers, Localized Addon Search, Surprise Pick & Stream Power Controls
- **Grounded Hero Eyebrow & Status Containers (`src/screens/home_classic.c`, `src/screens/home_cinema.c`, `src/ui/widgets.c`):**
  - Replaced floating low-contrast greeting and bare status text with crisp dark-matte containers: a top eyebrow capsule pairing optional greeting (`Good evening`) or live Continue Watching progress bar with a clock icon and `Ends at HH:MM`, and uniform matte chips for age rating (`16+`), optical status dot (`Released` / emerald `Continuing` / amber `Upcoming` / `Ended`), IMDb rating, and original language.
  - Refined Hero Cast label/name contrast and added a circular **Surprise Pick** (`pf_shuffle`) CTA button across Classic, Split, and Marquee Home layouts that selects high-rated unwatched titles without repeating recent picks (`src/screens/board.c`).
- **Addon-Language Search Titles & Covers (`src/screens/search.c`, `src/ui/widgets.c`, `src/core/stremio.c`):**
  - Installed search addons (e.g. Hungarian AIOMetadata / localized catalogs) now launch immediately and lead search results, upgrading matching IMDb suggestions in-place with the addon’s localized title and localized/custom poster instead of discarding them as duplicates.
  - Added localized TMDB `/search/multi` fallback for non-English queries (e.g. Hungarian titles) plus localized suggestion chips, and moved `srcs` off the draw stack.
- **11 Real, Wired Settings (`src/screens/settings.c`, `src/core/best.c`, `src/screens/streams.c`, `src/screens/player.c`, `src/screens/detail.c`, `src/main.c`, `src/core/store.c`, `src/core/setsync.c`):**
  - **Streams & quality:** `Max stream resolution` (`Auto`/`4K`/`1080p`/`720p`), `Max stream file size` (`Unlimited`/`4–60 GB`), `HDR & Dolby Vision priority` (`Auto`/`Prefer DV`/`Prefer HDR10`/`SDR only`), `Instant / cached streams only`, and `Hide CAM / Telesync releases` — wired into both `best.c` and smart non-trapping filtering in `streams.c`.
  - **Add-ons & Sources / Display:** `Localized posters & covers`, `Start screen on launch` (`Home`/`Discover`/`Library`/`Search`), `Hero greeting`, `Show finish time ('Ends at')` (`Everywhere`/`Player only`/`Off`), `Stream quality badges in player`, and `Ratings on poster cards` — all per-profile persisted, cloud-synced, and translated into Hungarian (`assets/i18n/hu.v200.json`, 0 missing).
  - **Proactive fix:** Fixed Home Studio reset (`st_reset_all`) falling back to `opensans` instead of `plex`.

## v2.0.2 — Unified Vector Icon System & IBM Plex Sans Typography
- **Single Cohesive Icon Language (`assets/icons*.json`):**
  - Replaced mixed Material filled, Phosphor 256×256, and uneven stroke icons across Top Bar (`nav_set`, `nav_search`), Player OSD (`p_eps`, `info`, `p_src`, `p_subs`, `p_aud`, `p_asp`, `pf_edit`, `restart`), Settings sidebar (`set_play`, `set_subs`, `set_lang`, `set_trakt`, `set_addon`, `set_out`, `ps_picture`, `st_clock`), and Library (`lib_*`) with one uniform `24×24`, `stroke-width="2"` rounded-cap vector set (keeping clean optical fills only for core playback transport triangles & rating stars).
- **IBM Plex Sans Default & Tabular Numerals (`src/ui/text.c`, `src/main.c`, `src/screens/settings.c`):**
  - Promoted `IBM Plex Sans` (`IBMPlexSans.ttf`) to the default UI typeface for crisp 10-foot legibility and balanced Hungarian diacritics (`ő`, `ű`, `á`, `é`), keeping `Source Sans 3`, `Inter`, and `Open Sans` selectable live.
  - Enabled HarfBuzz `tnum` (tabular numerals) across UI fonts so clocks (`21:40`), seek timers (`44:12`, `-1:24:08`), and stream sizes (`8.42 GB`) align cleanly without horizontal jitter.

## v2.0.1 — Restrained Cinema UI Refinement
- **Monochrome Chrome & Quiet Focus (`src/core/app.c`, `src/ui/glass.c`, `src/screens/home_spatial.c`, `src/ui/widgets.c`):**
  - Switched the default idle accent from neon purple to crisp alabaster (`#E6E6EC` with dark ink), capped dynamic artwork accent saturation (`<= 0.62`), and defaulted `menuGlow` to `off` for a pure `#06070A` Settings/Search canvas (still user-selectable).
  - Removed cyan prism bounce, warm caustic washes, trailing spinner sparks, colored drop-shadow glows, and animated glare sweeps from glass panels, switches, sliders, poster focus lifts, and Hero CTAs.
  - Replaced stacked bordered Hero badges with a single inline editorial metadata line (`16+` hairline tag · status · `★` rating · language) and toned poster corner ratings down to borderless soft capsules.
- **Readable Streams, Player & Settings (`src/screens/streams.c`, `src/screens/player.c`, `src/screens/xray_tv.c`, `src/screens/detail.c`, `src/screens/settings.c`, `src/core/httpd.c`):**
  - Replaced multicolored per-row stream badge pills, green card outlines, and gradient CTA banners with a single scannable editorial spec line (quiet status dot + middot specs + right-aligned tabular file size) and borderless matte rows with crisp white focus.
  - Removed nested bordered value pills, cyan underline bars, and circular icon borders from Player **Quick settings**, Audio, Subtitles, and X-Ray trays; fixed inverted dark text on focused quick-setting chips.
  - Cleaned up Settings section headers, preset row visibility (`keep_ds`), and understated EN/HU phrasing (`Display`, `Presets`, `Cinema` / `Night` / `Low power`, `Quick settings`, `Phone setup`), and stripped animated aurora blobs from the Phone web UI.

## v2.0.0 — Stremio Origin 2.0
- **Core Safety & Media Engine 2.0:**
  - Upgraded `best.c` with DD+/Atmos & uncached scoring fixes, `best_dedup_key()` release fingerprinting, 10-minute failover pool (`FPOOL`), and 3.2s quorum early-exit.
  - Added MP4/ISO-BMFF (`moov/trak`) + MKV video resolution, HDR (`HDR10`/`HLG`/`DV`), and subtitle codec inspection (`mkvpeek.c`), 512-entry IMDb↔TMDB cache (`tmdb.c`), official TMDB `/videos` trailer priority (`trailer.c`), smart subtitle scoring & cancellation (`subs.c`), and thread-safety/fsync/POST JSON hardening across core modules.
- **Obsidian Optics 2.0 & GLES2 Engine + Clay Renderer:**
  - Indexed `GL_UNSIGNED_SHORT` quad batcher + GL state cache + single-pass `P_GLASS_UI`, `P_SHIMMER`, and Dual-Kawase `P_KAWASE` shaders (`gfx.c`, `glass.c`, `app.c`), 0-FBO CPU-blurred `ambient.c`, `clock_nanosleep` frame pacing (`pace.c`), spring physics (`anim.h`), full `ds_clay_render_cmds()` + `ds_clay_compute_bento2()` (`clay_gl.c`), ARMv7 `img.c` mutex + `GL_RGB` uploads, O(1) icon hash (`icon.c`), and FBO teardown during fullscreen playback.
- **Bidirectional Multi-Tracker 2.0 & Cloud Sync 2.0:**
  - Per-profile disk-persisted offline retry queue (`tracking-queue.json`), local + synced 1–10 user ratings (`Trakt` / `SIMKL` / `AniList`), bidirectional SIMKL `/sync/all-items` + live scrobbling, Trakt watchlist pull, MDBList custom Home rows + multi-source ratings, and AniList GraphQL library pull.
  - Cloud Sync 2.0 LWW deletion tombstones (`__SB_DEL__`), `showPrefs` FNV-1a mutation detection, profile-scoped vault salt, 60s background Handoff poll, live `setsync_on_applied()` hot-reload, and bidirectional `tmdbKey` persistence.
- **Living-Room Cinema UX 2.0:**
  - Full D-pad Hero CTAs (`Play | Details | Library`) across Cinema/Split/Stage Home layouts, Clay-powered **Bento 2.0**, optional auto-appearing **`Live TV`** top-bar tab, interactive **1–10 Star Rating** & **Mark Season Watched** on Detail, dedicated **Collection / Person / Studio Hubs 2.0**, consolidated 5-view Library + Calendar, 64-result Search with People & Hungarian accented OSK toggle, and dynamic Live TV channel list.
- **Player 2.0, Unified StreamPicker 2.0 & X-Ray 2.0:**
  - Combinable multi-select stream filter toggles (`4K` + `HDR/DV` + `Instant` + `HUN`), cross-addon deduplication (`+N mirrors`), upgraded MKV/MP4 header peek, and instant in-player **StreamPicker 2.0 hot-swap** at the active playback timestamp.
  - One-click **Comfort & Tools** player dock (Night dimmer, Warm filter, Ambient light, Sleep timer, Bookmark, A-B loop, Dual subtitles, HDR brightness, Stats for nerds, Phone Handoff, live Player Studio), quick subtitle delay stepping, and **X-Ray 2.0** with Obsidian Frost styling, RTL support, visible D-pad `Quote Search` button, and subtitle-grounded AI (`ai_xray_ctx`).
- **Settings 2.0 & Phone Companion 2.0 PWA:**
  - Consolidated Settings sidebar with 3 one-click **TV Presets** (`OLED Cinema`, `Night Comfort`, `Low-Power TV`) and unified **Phone Companion 2.0** Obsidian OLED tabbed web app sending all API keys & secrets exclusively via `POST` JSON.

## v1.2.76
- **Pre-Detail Badges on Home & Explore (`src/ui/widgets.c`, `board.c`, `home_classic.c`, `home_marquee.c`, `home_cinema.c`):**
  - Added pre-detail hero badge strip (`Movie/Series · Cert | Status · Original Language`) across all 5 Home presets and Explore, plus top-leading `★ 8.6` / `★ 8.6 · 16+` micro-badges on poster cards before opening Detail (with automatic width fallback to `★ 8.6` on compact cards).
- **TMDB & Custom Addon Language Localization Fixes (`src/core/tmdb.c`, `stremio.c`, `lib.c`, `detail.c`, `cwmenu.c`, `similar.c`, `saver.c`, `settings.c`):**
  - Fixed BCP-47 locale (`hu-HU`) & `home_country()` region mapping, fetched `release_dates`/`content_ratings` in the existing TMDB request (zero extra HTTP calls), added `tmdb:<id>` support, Hungarian episode placeholder filtering, and `ver: 2` disk cache.
  - Prioritized custom non-Cinemeta metadata addons (e.g. AIOMetadata) in both `Auto` and `Addon` modes without overwriting RPDB/TopPosters artwork, fixed mixed-language catalog headers (`"Popular · Filmek"`), fixed series episode localization (`D.locDone`), and cleared all metadata/provider/board caches on language or `metaSource` switch.
- **Stream Tech Badges & Redesigned Stream Picker (`src/core/best.c`, `src/screens/streams.c`):**
  - Added video codec (`HEVC`/`AV1`/`H.264`), source (`REMUX`/`WEB-DL`/`BluRay`), debrid service, cache status (`Instant`/`Uncached`/`P2P · seeds`), and audio/size extraction fixes (preventing `2.1 GB`/`5.1 GB` false channel matches and filename truncation).
  - Rebuilt the Streams sheet with editorial episode header (`S1 E1` → Episode Title → Show Name), `[↻]` Refresh + `All` + Addon pills, full-width accent **`Play best for this device`** CTA with live spec summary, two-column **Sort & Filters** bar, stream count strip, cached per-row tech badge strips, and grounded `"Hold for details"` pill.
- **New Tracking Hub Page (`src/core/tracking.c`, `src/screens/settings.c`, `httpd.c`, `qrcard.c`, `player.c`):**
  - Replaced the single-service Trakt view with a unified **Tracking** hub featuring branded 2×3 account cards for **Trakt**, **SIMKL**, **MDBList**, **AniList**, **WeTrakr**, and **PublicMetaDB** with per-profile credentials, live phone QR setup, SIMKL history/rating sync, and AniList username lookup.
  - Added **Private Viewing** (disables watch progress, Continue Watching, watched marks, and tracker scrobbling, with a subtle player OSD badge), **Sources** (*Library Source*, *Watch Progress*, *More Like This source*), **In-app rating**, **Anime ID preference**, and **Watched threshold**.
- **Core Reliability & Security Fixes (`src/core/net.c`, `store.c`, `traktwatch.c`, `reviews.c`, `mkvpeek.c`, `player.c`):**
  - Fixed multi-line HTTP/2 header splitting in `net_fetch_sync_hdr()`, excluded `Authorization:` requests from shared ETag cache (preventing cross-profile cache leaks), ensured `store_flush()` waits for queued disk writes, preserved root preference fallback for secondary profiles on upgrade, refreshed Home immediately on background Trakt CW sync, and fixed player audio track index & stall-detector resets.

## v1.2.75
- **Design System & WCAG AA Contrast Tokens (`design-system/stremio-origin/MASTER.md`, `src/ui/ds.h`):**
  - Added a persistent OLED cinema design-system specification (`MASTER.md`) and raised `DS_TEXT_2` (`#B8B8C0`, ~8.5:1) and `DS_TEXT_3` (`#94949E`, ~5.4:1, fixing WCAG AA failure on dark surfaces), plus `DS_HAIRLINE`, `DS_FOCUS_RING`, `DS_MODAL_SCRIM`, semantic status (`DS_OK`/`DS_WARN`/`DS_ERR`), motion, and icon-size tokens.
- **Settings Surface, Contrast & Localization Fixes (`src/screens/settings.c`):**
  - Replaced legacy purple-tinted panel, picker, and edge-fade surfaces (`RGBA(21,19,28,...)`) with neutral matte obsidian (`RGBA(14,15,20,210/234)`), subtle drop shadow, and crisp hairline borders matching Home and Detail.
  - Raised sidebar group headers and category subtitles to `WHITE_A(182)` for comfortable 10-foot TV contrast.
  - Fixed untranslated English row titles on `Play the best stream automatically` (`autoBest`) and configured `Torrent server` rows caused by setting `raw = 1` without translating `o->lb`.
- **Library Filter Icons & Grounded Empty State (`src/screens/lib.c`):**
  - Fixed duplicate eye icons on the Library filter rail: **Not watched** now uses `eyeOff` and **Upcoming** uses `p_next` so all 9 filter buttons have distinct icons.
  - Added matte obsidian backing and crisp `1.1px` hairline rings to unselected filter discs and the sort capsule, and replaced floating empty-library text with a grounded matte-frosted card (`820×152`).
- **Accessible OLED Phone Companion Web UI (`src/core/httpd.c`):**
  - Upgraded all 9 embedded phone companion pages (Search, Playback link, TMDB, AI, Trakt, Torrent server, Share logs, Backup/Restore, Cloud Sync) with dark OLED surfaces (`#09090b`/`#141418`), `48px–52px` touch targets, `10px` input spacing, safe-area inset padding, WCAG `:focus-visible` focus rings, `role="status" aria-live="polite"` announcements, and `@media (prefers-reduced-motion: reduce)`.
- **Windows x64 Companion Build (`windows-only` branch):**
  - Attached standalone `StremioOrigin-windows-x64.zip` (`v1.2.75`) alongside the LG webOS ARM `.ipk`.

## v1.2.74
- **Reactive Liquid Glass Across All 5 Home Presets & Detail (`src/core/app.c`, `src/screens/home_layouts.h`, `home_tokens.c`, `home_spatial.c`, `home_classic.c`, `home_marquee.c`, `home_cinema.c`, `home_gallery.c`, `board.c`, `detail.c`):**
  - Extended the shared 3-pass GPU Gaussian blur FBO (`lgF`, ~777 KB VRAM) to `SCR_HOME && board_spatial_glass()` (`Spatial`, `Compact`, `Split`, `Editorial`) with zero extra VRAM overhead.
  - Added `home_glass_panel_rx()` (real GLES `gfx_liquid_spot` + `gfx_liquid` refraction, dynamic `ACC` tint wash, top specular sheen, warm bottom caustic, cyan Fresnel prism bounce, focus-reactive `lglass_light()` / `lglass_rim()` top glint, and `ui_solid_glass()` fallback) plus glossy `home_cta_button()` pills with live `gfx_glare_at` sweep.
  - Wired live `focusU` / `focusK` reactivity across Detail left panel, Spatial Bento panes (+ Liquid Glass Continue Watching focus lens), Compact floating dock, Split hero viewport & `< 01 / 20 >` capsule, and Editorial top segmented switcher + `< / >` arrows.
  - Refined 10-foot TV scale across all 5 presets and clamped Classic synopsis to `<= 2` lines with no button overlap; removed dead `sp_glass_panel()`.
- **Open Sans Default UI Font & FreeType Sharpness (`src/ui/text.c`, `text.h`, `main.c`, `settings.c`, `board.c`, `assets/i18n/hu.v123.json`):**
  - Switched the default UI typeface to **`Open Sans`** (`wght 300–800`, `wdth 100`, full Hungarian coverage, ~530 KB less RAM on default boot; `IBM Plex Sans`, `Source Sans 3`, and `Inter` remain selectable).
  - Enabled `FT_LOAD_TARGET_LIGHT` vertical auto-hinting (replacing blurry `FT_LOAD_NO_HINTING`) and fixed variable optical size from hardcoded display-thin `opsz=28` to comfortable UI `opsz=16`.
- **Official Streaming Provider Logos (`src/core/tmdb.h`, `tmdb.c`, `src/screens/detail.c`, `tests/tmdb_providers/test_tmdb_providers.c`):**
  - Appended `?append_to_response=watch/providers` to existing movie/TV TMDB requests (zero extra HTTP calls), with UI-language region mapping (`HU`→`HU`, `US` fallback), normalized names (`Amazon Prime Video`→`Prime Video`, `HBO Max`→`Max`, etc.), variant filtering (`with Ads`, `Amazon Channel`, `Apple TV Channel`, `Roku Premium`), expanded EU/global streaming list, and compact `w185` icons decoded at `96×96`.
  - Rendered official full-bleed square streaming icons (`isIcon == 1`) as clean **`36×36` rounded (`r=9px`)** borderless badges while keeping transparent studio/network wordmarks on light backing plates (`24px` tall, max `88px` wide).
- **App-Wide Bugfixes & QoL (`src/core/app.c`, `src/screens/settings.c`, `board.c`, `cwmenu.c`, `tasteoffer.c`, `lib.c`, `detail.c`, `home_classic.c`, `src/ui/text.c`, `glass.c`):**
  - Fixed double-mirrored RTL Left/Right navigation in `settings.c`, `board.c` (`sp_key`), `cwmenu.c`, and `tasteoffer.c`, plus mirrored the handoff banner inner layout/hitboxes in RTL.
  - Updated clock pill width cache on `text_font_gen()` changes, fixed partial `lgF` FBO retry loop, and added `app_overlay` null guard.
  - Fixed Detail `D.credWaited` state reset across opens, Magic Remote season hover switching (`season_focus`), and duplicate button rendering/hitboxes during episode-reviews transition (`PK > 0.001f`).
  - Made Spatial `K_DOWN` skip side-pane rows (`SP.featRow`/`SP.cwRow`), switched Library `Ends by` quick-filter toast to respect 12h/24h `app_fmt_hm()` (+ `localtime_r`), fixed `autoBest` double-translation (`raw = 1`), and added safety guards in `read_file()` and `sglass_bake()`.

## v1.2.73
- **Detail Screen Real Frosted Glass & 10-Foot TV Scale Overhaul (`src/core/app.h`, `app.c`, `src/screens/detail.c`):**
  - Replaced the flat opaque dark panel with a real **3-pass GPU Gaussian-blurred frosted glass panel** (`app_detail_glass_tex()`) sampling the luminous unshaded backdrop, eased the Detail background vignette (`dH` max 28%, `dV` max 38%), and dropped the redundant left scrim on `col == 0` so backdrop colors glow through the glass like the top bar.
  - Scaled the entire left panel and typography for comfortable **10-foot living-room TV viewing** (`PAN_W=944`, `PAN_IN=864`, `PAN_R=28`, Logo `540×118`, Title `64px`, Meta `24px`, Provider box `84px`, Ratings `25/24px`, Synopsis `26px` Regular `400` / `DESC_LH=37`, Advisory pill `44px`/`19px`, Action pills `66px`/`24px`, Cast `5 × 108px` circular headshots with `20px` names / `17px` roles).
  - Kept **Play / Resume**, **Library**, and **Trailer** always labeled as sleek pills (never collapsing into tiny anonymous circles when browsing Cast), gave synopsis/meta/advisories/roles clean **Regular (400)** weight, shrink-wrapped the advisory pill to content width, folded Country onto the meta line, and centered the bottom `REVIEWS` / `EPISODES` chevron under the unobstructed right half.
  - **Ordering & reliability fixes:** Sorted ratings deterministically (`IMDb` always first → `RT` → `Meta` → `Trakt` → `TMDB`), ordered `Cast & Crew` with **1 Director first, then lead Cast** (remaining writers/co-directors at the end), re-checked providers once full metadata (`moviedb_id`) arrives, and expanded Stremio metadata provider fallback keys (`production_companies`, `productionCompanies`, `studios`, `companies`).
  - Added a local 1920×1080 visual preview verification rule to `GEMINI.md` and inspected the rendered screenshot directly before shipping.

## v1.2.72
- **Left-Panel Detail Screen Redesign (`src/screens/detail.c`, `assets/i18n/hu.provider.json`):**
  - Removed the floating right-side poster card so the right ~55% of the screen stays unobstructed cinema backdrop artwork (also drops the extra 330×495 cover texture from memory).
  - Replaced the loose overlay layout with a calm frosted obsidian left panel (`PAN_X=48`, `PAN_Y=112`, `PAN_W=872`, `PAN_IN=800`, dynamic height, `24px` radius, `RGBA(11, 11, 15, 206)`, `1px` `DS_HAIRLINE_STRONG`, full RTL mirroring).
  - Ordered stack inside the panel: Clearlogo/Title → Age cert & Meta + `Ends at HH:MM` → `Original provider` logo-plate box → IMDb badge + inline Ratings → 3-line Synopsis → Content Advisory bar (`Profanity` first) → Quiet facts → Compact circular Action Buttons (`BD=64`, clipped/scrollable inside `PAN_IN`) → `Cast & Crew` (`5 × 92px` circular headshots with name & character role).
  - Updated D-pad navigation order (`Buttons` ↔ `Cast & Crew`) to match visual order, smoothed Series scroll transition (`D.colK`) into full-width Season pills & Episode cards, and generalized the bottom discovery chevron (`EPISODES` / `REVIEWS`).
  - **Bugfix:** Switched Detail `"Ends at HH:MM"` runtime parsing from `atoi()` to `sb_runtime_min()` so localized Hungarian runtimes (e.g. `"2 ó 37 perc"`) compute the exact finish time.

## v1.2.71
- **TMDB Network / Streaming / Studio Logos on Detail Screen (`src/core/tmdb.h`, `tmdb.c`, `detail.c`):**
  - Added `tmdb_providers(type, imdbId, tmdbIdHint, out)` with `PROV_NETWORK`, `PROV_STREAM`, `PROV_STUDIO`, and `TMDB_PROV_MAX = 3`.
  - Series read `/tv/{id}` `networks` (falling back to `production_companies`); movies prioritize known streaming platforms (exact case-insensitive match so **`IMAX` ≠ `Max`**), then PNG/JPG logo studios, then name-only studios.
  - Uses `moviedb_id` directly when available to skip `/find/`, skips `.svg` logos, deduplicates names case-insensitively, and caches 128 entries in memory with a 60-second error cooldown.
  - Renders crisp rounded light logo plates (`RGBA(244, 245, 247, 244)`) beside the provider name so dark/colored logos stay legible on neutral obsidian, with calm matte `ds.h` icon cards as fallback (including Stremio `meta` `networks`/`network`/`production`/`studio` fallback). RTL-safe and clamped to `W * 0.65f` clear of the poster.
- **Hungarian Localization & Tests:**
  - Added `assets/i18n/hu.provider.json` (`"Original provider"`, `"Studio"`, and release notes) — **0 missing**.
  - Added `tests/tmdb_providers/test_tmdb_providers.c` (`18/18` checks against production `src/core/tmdb.c`) to `tools/run_tests.py` (**7/7 suites passed**).

## v1.2.70
- **Post-v1.2.69 Deep Review & 4 Real Bugfixes:**
  - **Hungarian Runtime Parsing (`Ends at HH:MM` fix, `src/core/stremio.c`):** `sb_runtime_min()` previously only recognized English `h`/`m` units, silently hiding `Ends at HH:MM` on **Classic**, **Spatial**, and **Detail** when `metaLine` held localized Hungarian strings (`"2 ó 14 perc"`, `"2 ó"`, `"118 perc"`). Added UTF-8 Hungarian (`ó`/`óra`/`ór`, `perc`) parsing alongside English.
  - **Player Studio Overlay Hygiene (`src/screens/player.c`):** Pressing a color key bound to `studio` while **Audio Delay** (`mode 4`), **Subtitle Position** (`mode 5`), or **X-Ray** (`mode 8`) is open now cleanly closes that overlay instead of leaving it active underneath Player Studio.
  - **Player Studio `PLAY` / `PAUSE` Semantics (`src/screens/pstudio.c`, `player.h`, `player.c`):** Added `player_studio_set_resume()` so pressing `PLAY` inside Player Studio always resumes playback (even if paused before opening), while `PAUSE` closes cleanly paused instead of unexpectedly resuming.
  - **Spatial `CH+` / `CH-` Ergonomics (`src/screens/board.c`):** Pressing `CH-` from the Spatial hero now jumps straight down to the lower shelf, and `CH+` from the first shelf row returns cleanly to the hero.

## v1.2.69
- **Critical Clay v0.14 Runtime Fix & RAM Savings (`src/ui/clay_gl.c`):**
  - Caught via the new `clay_ds` unit test suite: Clay v0.14's default `maxElementCount=8192` requested `5.78 MB` while our static arena was `1 MB`, causing `ds_clay_init()` to silently fall back on TV. Configured `Clay_SetMaxElementCount(256)` + `Clay_SetMaxMeasureTextCacheWordCount(512)` in a **`512 KiB`** static arena (**−512 KiB BSS RAM**, zero heap alloc, verified real Clay runtime execution).
- **Direct 1-Press Player Studio Inside Playback (`src/screens/player.c`, `pstudio.*`, `settings.c`):**
  - Added a direct **Player Studio** (`pf_edit`) button right in the player control bar for movies, series, and Live TV (opens straight to *Picture & Pointer* on Live TV, *Subtitles* otherwise) and added `Open Player Studio` as a bindable remote color-key shortcut.
  - Opening from the OSD or color key now returns straight back to the player OSD on the Studio button (and resumes playback if it was playing) instead of dumping into the Subtitles tray; `PLAY`/`PAUSE`/`PLAYPAUSE` inside Player Studio saves and resumes immediately.
- **Player & Home QoL + Complete Neutral Obsidian Unification:**
  - Live speed-adjusted `Ends at HH:MM` in player OSD now updates immediately when cycling playback speed (`plRate` in cache key); fixed false `"Subtitles on"` toast when toggling subtitles with none available.
  - Added `CH+` / `CH-` fast row jumping on Home (both **Spatial** and shelf layouts) and subtle per-minute cached `Ends at HH:MM` on **Classic** and **Spatial** hero metadata.
  - Unified **every** remaining purple-tinted dark color (`#0C0B11` / `#0E0C14` / `#1E1C27` → `#09090B`) across `app.h` (`PAGE`), `app.c` (`bg_shading`), `appinfo.json` (`bgColor`), `board.c`, `lib.c`, `livehub.c`, `livepeek.c`, `revpanel.c`, `player.c`, `pstudio.c`, and `widgets.c` (**0** leftover matches).
  - Fixed Blue-key toast text-width centering (`20/600`) and stale `"Spotlight"`/`"Showcase"` studio demo logs.
- **Tests & Third-Party License Hygiene:**
  - Added `tests/clay_ds/test_clay_ds.c` (`43/43` checks) to `tools/run_tests.py` (**6/6 suites**) and documented Clay v0.14's zlib/libpng license in `third_party/licenses/clay-zlib.txt`.

## v1.2.68
- **Native C + GLES + Clay v0.14 Design System Foundation (`src/ui/ds.*`, `src/ui/clay_gl.*`, `third_party/clay.h`):**
  - Replaced synthetic Dribbble/glass-soup styling (purple radial haze, nested glass borders, specular strips, pill clutter) with a calm neutral obsidian foundation inspired by Apple TV / Infuse / MUBI (`#09090B` / `#121216` / `#1A1A20` / `#222229`), strict 8px spacing rhythm, single optical typography ramp, and crisp neutral focus rings.
  - Embedded official `nicbarker/clay` v0.14 (`CLAY_DISABLE_SIMD=1`, 1 MiB static arena, zero per-frame `malloc`) with RTL-aware flexbox layout computation pixel-aligned with `home_spatial_geom()`.
- **5 Calm Matte Home Layouts (Backwards-Compatible `homeStyle` IDs):**
  - Rebuilt **Classic**, **Spatial** (real Clay v0.14 2-pane matte Bento, disabled redundant full-screen blur FBO for lower TV RAM), **Compact** (formerly *Spotlight*, ID `"5"` — 7-up 2:3 strip), **Split** (borderless obsidian editorial column + unobstructed right artwork/trailer viewport), and **Editorial** (formerly *Showcase*, ID `"6"` — calm charcoal Coverflow carousel with exact `14px` wide-card corners, neutral chevrons, `ds_progress`, and pixel-matched button hit targets).
- **Full-Canvas Detail Screen & Shared UI Hygiene:**
  - Reworked `detail.c` with full-canvas neutral obsidian scrims, quiet `1px` poster hairline rims, borderless inline Ratings scores (IMDb/RT/Meta/Trakt/TMDB), and borderless inline pre-play Content Advisories (*Profanity* prioritized first with semantic dot + text).
  - Neutralized placeholder surfaces/gleams (`widgets.c`) and Discover's bottom focus caption bar, added missing Hungarian translations (`TOP 10`, `Compact`, `Editorial`, and release notes), and fixed compiler warnings to 0 errors / 0 warnings.

## v1.2.67
- **Home Studio Layouts — Deep Audit & Stability Hotfix (9 Bugs Resolved):**
  - **Trailers in Split & Spatial (`gfx_hole` + `board_trailer_boxed()`):** Background and card trailers now play directly inside Split's rounded right artwork viewport (`sg.art`) and Spatial's inset hero card (`sg.hero`) with proper video-plane hole punching, softened scrims during playback, and no duplicate black hole on Split's bottom 16:9 strip. `Spotlight` and `Showcase` veils also melt cleanly (`78%`) behind fullscreen background trailers.
  - **Classic Eyebrow / Greeting Pill Fixed:** Repositioned the optical resume / time-of-day greeting pill (`y=84`, logo shifted cleanly to `y=114`) so it actually renders cleanly below the top bar instead of being culled by the `ey >= 84` guard.
  - **Spatial Hero `Details` & `...` Remote OK Fixed:** `focused_cur()` now yields `NULL` when `Spatial` focuses `Details` or `...`, allowing remote `OK` to trigger `sp_key(K_OK)` instead of always starting playback. The `...` button now opens the real item context menu (`app_card_menu_hook`).
  - **Poster Aspect Ratios Fixed:** Corrected `Spotlight` dock posters from stretched `272×310` to exact `2:3` (`206×309`, 7-up symmetrical centered dock) and `Spatial` Continue Watching thumbnails to exact `2:3` (`42×62`, cover-cropped), plus added automated `2:3` aspect-ratio verification to `tools/home_preview.c`.
  - **Split Magic Remote Clicks:** Added `hit_add()` targets to `hero_pill_row()` so Split's left-pane `Play` and `Details` buttons respond to Magic Remote clicks.
  - **Blue-Key Switcher Hygiene:** Pressing **Blue** on Home now stops/repositions active trailers cleanly (`idle_touch_by` + `btr_key(1)`) and resets `LS.snap` / `SP.zone` state.
  - **Live TV & RTL Polish:** Fixed `Showcase` Live TV tile shadows/focus rings (`CARD_R` instead of circle), added `live_tile()` support to `Spotlight` Live TV rows, centered Spotlight's `LIVE` badge, clamped long `TOP 10` row titles in `home_marquee_row_title()`, and fixed `Spatial` hero `<` / `>` circle button order in RTL.

## v1.2.66
- **5 Distinct Redesigned Home Studio Architectures (Zero Lookalikes):**
  - Rebuilt every curated Home Studio preset into its own unmistakable 1920×1080 silhouette while preserving existing `homeStyle` values (`"0"`, `"4"`, `"5"`, `"1"`, `"6"`, legacy `"3"` *Unfold*):
    - **Classic (`"0"`):** Full-bleed left hero + horizontal poster shelves, now with a quiet optical resume eyebrow pill or warm time-of-day greeting.
    - **Spatial (`"4"`):** Reference-aligned 2-pane **Liquid Glass** shell — leading main glass pane with inset hero (`Watch` / `Details` / `...`, optical bevel sheen, pulsing `LIVE` dot) & 4 rich play-orb portrait cards (micro-metadata + accent progress bars), plus trailing companion glass pane (*Trending Now* 16:9 cards + *Continue Watching* / *More picks* horizontal list with count badge & focus accent bar).
    - **Spotlight (`"5"`):** Symmetrical centered theatrical stage with dynamic-accent radial spotlight, clickable `Play` / `Details` Magic Remote pills, and a frosted **5-up floating bottom dock** with smooth vertical row crossfade, gliding pagination dots, and Top 10 `#1..#10` badges.
    - **Split (`"1"`):** Architectural 41/59 dual-pane magazine split — frosted editorial text column left (accent stripe, divider, synopsis) + unobstructed rounded artwork & trailer viewport right (optical sheen, floating `01 / 20` & `<` / `>` Magic Remote pill) + dynamic `home_split_geom_at()` bottom 16:9 strip that never overlaps even at 115% Home Size.
    - **Showcase (`"6"`):** Kinetic **Coverflow** poster stage with frosted segmented-control row tabs, 3D depth-darkened flanking posters, OLED floor reflection glow, floating `<` / `>` chevrons, clearlogo/title + 1-line teaser + progress bar + action pills, and RTL-safe item counter.
- **Instant Remote Layout Switcher (`Blue` Key) & Time-of-Day Greeting:**
  - Press **Blue** on Home (when no TV↔Phone handoff is pending) to cycle instantly across all 5 curated layouts with smooth dip-and-rise animation and a frosted Liquid Glass HUD toast showing the time-of-day greeting (*Good morning* / *Good afternoon* / *Good evening* / *Good night*), active layout name, and 5 indicator dots.
- **Performance, Correctness & Polish:**
  - `Showcase` Coverflow renders cards at fixed native dimensions under `gfx_scale_push` (zero texture-cache thrashing on TV GPU) and renders `r->round` live channel rows with `live_tile`.
  - Fixed `Spotlight` & `Showcase` focus rings/shadows to match actual `CARD_R` (14 px), fixed `Spatial` bottom-shelf focus ring clipping, added `hit_cta` Magic Remote targets on `Spotlight`, and fixed `Showcase` RTL counter mirroring.
  - Upgraded `tools/home_preview.c` (`--audit` checks all 5 layouts including `Split 115%` dynamic clearance & RTL mirroring).

## v1.2.65
- **5 Original Modern Home Studio Layouts (Dynamic Theme Accents):**
  - Expanded Home Studio with 5 original, non-platform-branded layouts — **Classic**, **Spatial** (two-column frosted Liquid Glass Bento grid with **real whole-page FBO refraction** via `app_liquid_glass()`), **Marquee** (high-impact billboard hero, glass eyebrow pill & stylized accent-rimmed Top 10 numerals), **Cinema** (full-bleed widescreen gallery), and **Gallery** (calm slate cards with zero-overlay title & metadata footers and thick accent progress bars).
  - Stored `"3"` (*Unfold*) remains supported for backwards compatibility.
  - All new layouts dynamically adapt to the active **Accent Colour** (including logo/artwork dynamic modes) with guaranteed `ACC_FG` contrast.
- **Modular Home Architecture & Fast Desktop Preview Verifier:**
  - Extracted `src/screens/home_layouts.h`, `home_tokens.c`, `home_classic.c`, `home_spatial.c`, `home_marquee.c`, `home_cinema.c`, and `home_gallery.c` powered by zero-allocation RTL-aware C99 flex helpers (`src/ui/flex.h`).
  - Added `tools/home_preview.c` (zero-dependency 1920×1080 bounds/overlap/RTL audit tool + interactive single-file HTML5 layout preview).
- **Refreshed Origin Brand Identity:**
  - Regenerated all 7 launcher & in-app PNG assets (`tools/gen_brand.py`) with a sharp, optically centered royal-indigo Origin medallion, orbital aperture arc, and specular glass bevel (removing the old off-center bottom whitespace).
  - Refreshed the procedural `splash.c` dual-line *STREMIO / ORIGIN* lockup, added a frosted *Stremio Origin* pill to `login.c`, added ambient badge glow in `settings.c`, and aligned `pkg/appinfo.json` `iconColor`.
- **Bright-Backdrop Readability & Casual Couch UX:**
  - Strengthened top/left/bottom hero scrims (`app.c`), two-step card fades (`widgets.c`), and added a smooth 96 px bottom viewport dissolve on shelf layouts.
  - Made Discover calmer for casual viewers: capped inline Row 1 catalogs to 6 (+ `Catalogs (N)`), capped Row 2 chips to 12 (+ `More…`), added a 1-tap **`Surprise me`** unwatched randomizer pill, added a bottom **grid focus caption bar**, and case-insensitive addon disambiguation.
  - Polished **Detail** (stronger scrim, 19 px Parents Guide / Profanity pills, brighter episode info contrast) and **Player Submenus** (deeper frosted backing over bright video, unified shadows/rims, 21 px headings).
- **Verification:**
  - `home_preview --audit` (`5/5 layouts, 0 failed`), C unit tests (`5/5 suites passed`), and `check_i18n.py` (`0 missing` Hungarian keys).

## v1.2.64
- **Netflix-Style Curated Genres & Sub-Catalog Filters in Discover:**
  - Restored per-catalog **genre** and **sub-catalog extra** filters (`genre`, `year`, `sort`, `language`, `country`, `rating`, `network`, up to 2 simultaneous extras) in a sleek 2-tier Liquid Glass bar directly below the catalog rail.
  - Added **14 curated color-gradient genre collections** (*Action & Adrenaline*, *Sci-Fi Worlds*, *Edge-of-Seat Thrillers*, *Laugh Out Loud*, *Dark Horror & Chills*, *Crime & Noir*, *Deep Drama*, *Mystery & Twists*, *Epic Fantasy*, *Feel-Good Family*, *Animated Universes*, *Romance & Heart*, *True Stories*, *Great Adventures*) inside a new **Genres** overlay with *Collections* and *Catalog genres* tabs, D-pad & pointer support, subtle page wash, and 1-click return to catalog view.
  - Persists `discEx0`, `discEx1`, `discCurGenre`, and `discCustomGenre`.
- **Localized Titles Across Cards & “More like this”:**
  - `card_prep()`, `card_body()`, and `card_standin()` now resolve localized TMDB titles and posters (`tmdb_loc()`) automatically when using Hungarian or other non-English UI languages.
  - Fixed `similar.c` (*More like this*) header and card grid staying in English, and translated Discover catalog names.
- **Deep Stability, Memory & Concurrency Hardening:**
  - Hardened `mkvpeek.c` (overflow/negative offset guards, bounded concurrent probes), `hproxy.c` (`tap_feed()` order, HTTP 200 reset, dynamic 16 MiB playlist buffer, `pthread_once` DTS init, background `hls_conv_stop()`), `parental.c` (zero-init, no caching on HTTP/JSON errors), and `credits.c` (`tiffara_role()` `snprintf` clamping).
  - Hardened `setsync.c` (`sb_random()`, cancel on reconfigure, 512 B snapshot values, immediate local scan before merge, Gist 404/empty fixes), `scrobble.c`, `stremio.c` (hashed keys, batched season watched, `adult_skip(ad, cat)` fix, case-insensitive genre match), `trailer.c`, `ai.c`, `tmdb.c`, `trakt.c`, and `addonhealth.c` (UTF-8 BOM handling).
  - Fixed `player.c` PGS/VobSub leak & `mkv` UAF, smooth `3→2→1` auto-failover countdown, HDR subtitle dimming on colored/secondary subs, `streams.c` info-panel UAF (`infoCopy`), `xray_tv.c` Tab 4 D-pad AI follow-up chips, `nerds.c` 64-bit mutex safety, and `detail.c` stale trailer callback guard.
- **Verification & Tests:**
  - Added `tests/core_safety/` and expanded `addonhealth`, `mkvpeek`, and `setsync` regression tests (**5/5 suites green** under `-Wall -Wextra -Werror`), **22/22** shared module parity, and **0 missing** Hungarian i18n keys.

## v1.2.63
- **Smart Auto-Failover (`autoTryNext`):** Fatal stream errors now display a cancelable 3-second countdown (`Back` cancels, `OK` jumps immediately, capped at 3 retries per video) that automatically switches to the next best stream. Configurable in Settings → Playback and Player Studio → Skip & Progress.
- **MKV Header Peek in Stream Picker:** Hold `OK` or press `Right` on **any** stream row to open the liquid-glass details panel and automatically inspect the actual embedded video codec/Dolby Vision profile, audio tracks (language, codec, channels) and subtitle languages via a lightweight 1-shot header Range probe.
- **TV ↔ Phone 1-Click Handoff:** Encrypted Cloud Sync now carries a fresh cross-device handoff bookmark (auto-published on pause/exit or sent immediately via colour-key shortcut). Home displays a 1-click liquid-glass **Continue from Phone / TV** banner (`Blue` key or pointer click) alongside controls in Settings → Cloud sync.
- **Addon Speed & Health Monitor:** Added **Test all addons** in Settings → Addons to ping all enabled addons concurrently, displaying live latency, success rate, HTTP status and circuit-breaker pause state. Fixed latent LRU slot-overwrite bug in `ah_slot()`.
- **OLED Care in Player Studio & Settings:** Added subtle anti-burn-in **Subtitle pixel shift** (`±3 px` gentle 45 s drift) and **HDR subtitle brightness** auto-dimming (`55%–100%`, default `75%`) whenever HDR10 / Dolby Vision / HLG playback is active (with proper HDR cache invalidation in `sub_style()`).
- **Live Stream Diagnostics (Stats for nerds):** Expanded to show live relay throughput (`Mbps`), film average bitrate, total MB relayed, active path (`Local relay` / `Direct HTTP` / `DV 8.1 HLS` / `Audio HLS` / `Torrent P2P`), transparent resume count, upstream HTTP status, stall count, speed-adjusted end time, and live buffering Mbps capsule.
- **QoL & proactive bugfixes:**
  - Added **Resume rewind buffer** (`0 / 3 / 5 / 10 s`, default `3 s`), **Confirm Back to exit** accidental-exit guard, persistent **Stream Picker sort mode** (`streamsSortMode`), **Reset progress** action in card menu, and 5 new colour-key shortcuts (`Send to another device`, `Cycle subtitle track`, `Cycle audio track`, `Auto-sync subtitles`, `Cycle HDR subtitle brightness`).
  - Fixed speed-adjusted `"Ends at"` wall clock & `clockFormat` cache invalidation, deduplicated `seekLongStep` & added missing `ambientSpeed` + all new keys to E2EE Cloud Sync (`setsync.c`), widened sync snapshot buffer to 512 B, fixed `streams.c` plain-row info panel headings, and reset per-entry relay stats on slot reuse.
  - Complete natural Hungarian localization (`0 missing` keys).

## v1.2.62
- **Stream stability & relay hardening (big fix):**
  - **Transparent mid-stream resume in relay:** if a debrid/CDN/proxy drops a connection mid-stream (token expiry, TCP reset, idle pause) while the TV is still reading, the local relay seamlessly reconnects upstream at the exact byte offset (`Range: bytes=<at>-<end>`) without closing the TV's socket.
  - **HTTP/1.1 + 256 KB buffers + shared TLS sessions in relay:** eliminates HTTP/2 `RST_STREAM`/`GOAWAY` mid-stream disconnects on large 4K remuxes, prevents `LOW_SPEED_TIME` from killing paused movies after 60 s, detects abandoned TV connections immediately, and avoids 1–2 s TLS handshakes per seek.
  - **Redirect & MIME fixes:** raised header line limit from 1 KB to 4 KB so long signed redirect URLs (AIOStreams/TorBox/CDN) are never truncated; `text/plain` responses are magic-byte sniffed before rejecting so mislabeled `.mkv`/`.mp4` streams play cleanly; LAN loopback rewriting now preserves the stream's own port (`127.0.0.1:11470` → `<lan-host>:11470`).
  - **Player reconnect & startup contention fixes:** fixed `earlyEnd` state leaking across reloads, DV7/DTS HLS conversion handling early `VID_ENDED`, 45 s healthy-playback retry budget reset, delayed seek-preview startup until playback is live (with capped 4K fetcher threads), and added concise diagnostic tags (`[HTTP 429]`, `[TV 301]`, `[EOF]`) on final stream failure.
- **Player Studio & Home Studio bugfixes:**
  - Added smooth vertical card scrolling (capped at 910 px) in both Player Studio and Home Studio so tall cards (`Subtitles`, `Subtitle effects`, `Picture & Pointer`, `Trailers`) never clip off screen in Hungarian or other long languages.
  - Fixed Home Studio `Display` & `Trailers` steppers truncating option labels inside a hardcoded 76 px box — now dynamically sized with chevron arrows and 2-line stacked label support.
  - Fixed Player Studio live demo skipping the 8th stop (`Audio & Speed`), fixed switch animation glitches when changing stops, wrapped long card subtitles cleanly, fixed sleep timer badge units, applied `playSpeed` and `sleepTimer` live over playing video, removed double Night Dimmer / Warm Night tint in Player Studio, and fixed Unfold's "Where" label dimming in Home Studio.

## v1.2.61
- **Loading animation polish:** richer, smoother loading motions across the app:
  - Player loading screen: two soft accent/violet glows now breathe behind the title/logo while a stream loads, together with the breathing logo and layered loading rail.
  - Loading rail: wider aura, brighter head halo with a gentle beat, a thin highlight along the tail and a trailing spark; the preview progress bar gained a moving gleam and a pulsing edge light.
  - Spinner (buffering, trays, lists, phone): glowing head halo, animated outer ring, trailing spark and a gentle head pulse; the phone's spinner now respects the Animations setting too.
  - Splash: a slim violet comet turns around the mark while Home loads, on top of the refreshed loading rail.

## v1.2.60
- **Big fix – streams exiting to the title page:** a stream that ended prematurely (AIOStreams/debrid proxy error or limit page, a server cut, an empty or HTML answer) was treated as the end of the film and closed the player to the details page. The player now detects an early end (before 92% of the known length, or without duration within 10 s), shows **Reconnecting…** and reloads the same stream at the last position (up to 3 tries for LAN, 2 for internet); if it still fails, a clear "The connection to the stream dropped" error screen stays up instead of kicking you back to the title page.
- **Proxy error pages:** the relay detects HTML / JSON / plain-text or zero-length answers where video should be (e.g. an AIOStreams limit or error page) and returns an HTTP error to the player instead of passing the page as a video; long file names keep their tail (extension) in the relay address.

## v1.2.59
- **Local-network streams fixed (big fix):** home-network addons, media servers and phone/torrent-server streams now work from the TV and the phone:
  - LAN hostnames (`.local`, `.lan`, single-label names) are resolved with mDNS/LLMNR and the device's hosts file inside the app's HTTP layer; `.ts.net` still uses Tailscale's resolver.
  - Home-network hosts (private IP ranges, loopback, link-local, local names) accept self-signed HTTPS certificates (e.g. a NAS or Jellyfin/Plex on the LAN); internet hosts keep full verification.
  - Addon stream and subtitle links given as local paths or as `127.0.0.1:port` are joined to the addon's own LAN address, so a PC's Local Files addon plays on the TV/phone.
  - Home-network streams stay on the app's relay instead of falling back to the TV's own player (which cannot resolve the jail's LAN names or accept self-signed LAN certificates).

- **Stream reliability & QoL:** LAN streams get 3 reconnect attempts with growing pauses (1.2 s, 1.8 s, 2.4 s) before showing an error; remote torrent-server streams are routed through the relay and report real HTTP errors instead of "Not enough peers yet"; relay file names with spaces or accents are percent-encoded for the player.

## v1.2.58
- **Big fix – stream error auto-reconnect:** a mid-playback error now shows "Reconnecting…" and reloads the same stream at the same position up to 2 times (1.2 s apart) instead of failing immediately; alt URL and relay-off fallback also resume at the same position; retries reset after 45 s of stable playback and the status clears when playback resumes.
- **Player Studio – Seek preview size:** new 75% / 100% / 125% / 150% option in the Seek bar stop, scaling the scrub strip and pointer preview live. Also in Android phone Settings → Playback, synced and copied into new profiles.

## v1.2.57
- Player Studio: new **Audio & Speed** stop (default playback speed, live audio delay / lip-sync, auto-sync subtitles); Subtitle effects adds subtitle preference and HI/SDH preference; Picture & Pointer adds Stats for nerds.
- Home Studio: new **Display** stop editing UI font, glass style, animations and menu background glow live over Home; Trailers adds trailer quality.
- Android phone Settings gained default playback speed and HI/SDH preference; new options sync across devices and copy into new profiles.

## v1.2.56
- Kids mode is fully parent-locked: leaving Kids mode needs a non-kids profile with a PIN, enabling Kids mode asks for a parent PIN to be set first, and a child cannot edit other profiles or add new ones.
- Added a feature request issue template, FAQ/troubleshooting notes in the README, a full recent changelog, and a two-fork source sync helper (`tools/sync_shared.py`).

## v1.2.55
- Kids profile safety: Settings are locked while a Kids profile is active; Kids mode cannot be disabled on the profile in use; deleting the active Kids profile is refused.
- Reduced-motion loading: skeleton shimmer, breathing placeholders and arc spinners follow the Animations setting and rest still when it is Off.
- Added `tools/check_i18n.py` (Hungarian coverage + JSON validation), `tools/ci-workflow.yml` (GitHub Actions sample) and `tools/release_feed.py`; fixed all missing Hungarian strings.
- README refreshed to the current feature set, bug report template, font licence notes.

## v1.2.54
- Start screen loading motion: breathing violet halo, glass loading rail and live status lines under the ORIGIN mark.
- Player loading screen: glowing comet rail (also for previews-first progress) and clearer two-line status (real step + lighter playful line).
- New tapered accent-arc spinner used across buffering, tray, stream sheet and the phone UI.
- Skeleton shimmer refresh with a calmer comet trail and breathing glass edge; animated waiting surfaces on covers, reviews, search, guide and the title page.
- Clearer loading texts: the real loading step remains visible while the playful line sits beneath it; 36 Hungarian loading lines polished.

## v1.2.53
- Readable long-form text: 30 px medium editorial synopsis and 28 px episode descriptions on TV; 29 px synopsis and 26 px episode cards on phone; rebalanced Classic Home hero so descriptions no longer shrink to a tiny line.
- Cast row clipped to the content column (never overlaps the poster); larger actor/character labels.
- HTML entities decoded in credit names (`D&apos;Arcy` → `D'Arcy`) and duplicate cast entries merged across credits, Home, Explore and the title page.

## v1.2.52
- Unified detail page with cinema legibility scrim, unified glass ratings bar and pre-play Parents Guide / profanity pills with age certification.
- Editorial fonts: Source Sans 3 default with live switching to IBM Plex Sans, Open Sans and fixed-opsz Inter.
- Actor character roles via credits (no TMDB key needed), top cast on Home/Explore, and UI-language trailers with translated subtitle fallback.
