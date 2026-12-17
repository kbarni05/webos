# Changelog (recent releases)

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
