![Stremio Origin](docs/header-rounded.png)

<p align="center">
  <img src="docs/logo-pill.png" width="200" alt="Stremio Origin" align="middle">
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="docs/platform-lg.svg" height="72" alt="LG" align="middle">
</p>

<h1 align="center">Stremio Origin 2.0 for LG webOS (Enhanced Fork)</h1>

<p align="center">A native C11 + GLES2 + Clay app for Stremio addons — featuring Obsidian Optics 2.0, Dual-Kawase frosted glass, Unified StreamPicker 2.0, bidirectional multi-tracker &amp; encrypted Cloud Sync 2.0, subtitle-grounded X-Ray AI, and a tabbed Phone Companion PWA.</p>

<p align="center">
  <a href="https://github.com/kbarni05/webos/releases/latest"><strong>Latest Release (v2.0.0)</strong></a>
  &nbsp;·&nbsp;
  <a href="https://kbarni05.github.io/webos/sync.html"><strong>Cloud Sync Setup Wizard</strong></a>
  &nbsp;·&nbsp;
  <a href="https://github.com/kbarni05/android-phone"><strong>Android Companion Fork</strong></a>
</p>

<p align="center"><em>Stremio™ is a trademark of its owner. Stremio Origin is independent and unofficial, and is not affiliated with, endorsed by or sponsored by Stremio. LG is a trademark of its owner; its logo only shows which platform this is for.</em></p>

<p align="center">You bring your own Stremio account and your own addons. The app ships empty and plays only the stream links your addons return.</p>

---

## Install

LG TVs on **webOS 3 or later (ARM)**.

- **Homebrew Channel (Recommended):** Add the repository URL below in the Homebrew Channel to get automatic in-TV updates:
  ```
  https://kbarni05.github.io/webos/apps.json
  ```
- **Manual `.ipk` install:** Download the latest `.ipk` from [Releases](https://github.com/kbarni05/webos/releases) and install with `ares-install` or webOS Dev Manager in Developer Mode.

---

## Highlights & Enhancements in This Fork (`v2.0.0`)

See [CHANGELOG.md](CHANGELOG.md) for the full Stremio Origin 2.0 release notes.

### Latest upgrades (v1.2.48 – v1.2.55)
- **Detail page & typography refresh:** unified cinema-scrim detail page, pre-play Parents Guide / profanity pills with age certification, editorial Source Sans 3 default font (IBM Plex Sans, Open Sans & Inter selectable live), larger readable synopses and episode descriptions, character roles on cast portraits, and clean cast rows that never overlap the cover.
- **Home, Discover & trailers:** catalog-first Discover rail, reworked Cinema Ambient Light (GPU-blurred 16x9 lightmap with baked-in bar detection and 5 presets), independent Menu Aurora backdrop, 720p/480p background-trailer fallback ladder with fullscreen handover, and UI-language trailers with subtitle fallback.
- **Loading experience:** breathing ORIGIN start screen with glass loading rail and live status words, two-line player loading screen (real status + playful line), tapered arc spinners, and comet-style skeleton shimmer that respects the Animations setting.
- **Reliability & polish:** entity-safe credit names (`D&apos;` → `D'`), automatic cast deduplication, Kids profile settings lock (a child cannot change addons, content or profiles), missing Hungarian translations filled, Polish/Hungarian loading copy polished, and a CI check for translation coverage and release metadata.

### Settings, Display & Player Studio
- **Redesigned 4-group Settings menu:** Cleanly organized into **Watch** (*Playback, Subtitles, Audio, Parents Guide*), **Customize** (*Display, Remote & Night, Appearance & Language, Content & Network*), **Sync & Account** (*Cloud Sync, Profiles, Trakt, Addons, Account*), and **System** (*About*) with accent section headers and a pinned contextual description bar.
- **8-stop Accent Liquid-Glass Player Studio:** Live preview for *Subtitles*, *Subtitle Effects* (with live HI/SDH cleaning cue), *Night & Comfort* (live OLED dimmer + warm-amber filter), *Seek Bar*, *Picture & Pointer*, *Next Episode* (live countdown card), *Skip & Progress*, and *Apply*.
- **Display & Motion controls:** Global **Animation pace** (`Full` / `Calm` / `Fast` / `Off`) and **Glass style** (`Liquid Glass` vs `Solid Panels` for crisp contrast and extra speed on older TVs).

### End-to-End Encrypted Cloud Sync (`v2.5`)
- **Zero-knowledge AES-256-GCM encryption:** Settings and per-show smart memory are encrypted on-device with a key derived from your Sync Code via **HKDF-SHA256** — the sync backend only ever sees opaque ciphertext, revision numbers, and timestamps.
- **Three cloud backends:** **Google Drive** (free Apps Script Web App with `LockService`), **GitHub Secret Gist**, or **Cloudflare Workers** (KV or optional strongly-consistent atomic **`VaultDO` Durable Object** with server-side encrypted history).
- **1-tap QR pairing & Restore Points:** Pair LG TV ↔ Android Phone via QR code (`https://kbarni05.github.io/webos/sync.html`), with automatic & manual **Restore Points** (last 3 snapshots kept locally for instant rollback).
- **Revision CAS conflict protection:** Concurrent writes trigger automatic field-level LWW merge and retry; encrypted v2 vaults refuse plaintext downgrades.

### Smart Streams, Subtitles & Playback
- **Smart Stream Filters & Sort:** One-click dynamic filter chips for **Preferred Audio** (e.g. `HUN`), **4K**, **1080p**, and **Instant / Cached** streams, plus a **Sort** toggle (`Default` / `Quality` / `Smallest`).
- **Preferred-language stream boost:** Automatically highlights and promotes streams matching your preferred audio language.
- **Per-show smart memory (synced):** Remembers audio track, subtitle language, playback speed, and aspect ratio per series across episodes and synced devices.
- **Subtitles 2.0:** Configurable **outline thickness** and **drop shadow** (external + embedded MKV subtitles), **RTL-aware alignment** (`Auto` / `Center` / `Left` / `Right`), **HI/SDH tag cleaning**, **per-file subtitle delay memory**, configurable **delay step** (`0.1s`–`1.0s`), and **tray language filtering**.
- **Night & Comfort:** OLED screen dimmer, **Warm / Candle** blue-light filter, and **Sleep timer** with fixed intervals or **End of episode** (cleanly pauses, marks watched, and suppresses auto-next).
- **X-Ray & Parents Guide 2.0:** Cast & crew with **Cinemeta fallback** (works even without a TMDB key), plus a dedicated **Parents Guide** tab with 5 standardized categories, 0–10 intensity meters, vote agreement percentages, spoiler controls, and customizable startup alerts.
- **webOS Bugfixes:** Fixed 4–6s seek resume delay, webOS 11.2 trailers, LG screensaver activating on 4:3/non-16:9 videos, LG Magic Remote pointer on the on-screen keyboard and during playback, stale catalog/stream caches, and Library "Not watched" cache limits.

### Profiles, Search & Series Management
- **Profiles 2.0:** **Kids profiles** (automatically hides adult catalogs & addons with a `KIDS` badge), profile **reordering** synced across devices, and a streamlined editor.
- **Quick Season Management:** One-click (or Yellow/Blue key) **Mark season watched / unwatched** with live progress (`x/y`) on the season bar, and `OK` on a season jumps straight to the next unwatched episode.
- **Search History & Type Filter:** Per-profile recent searches with one-click clear, plus instant **All / Movies / Series** filtering without re-querying addons.
- **Watch Statistics:** Per-profile summary of watched Movies, Episodes, and estimated Watch Hours under *Settings → About*.

### Networking & Reliability
- **HTTP/2 + ETag (`304 Not Modified`) cache:** Enabled `CURL_HTTP_VERSION_2TLS` and a 48-entry LRU conditional GET cache for faster catalog/metadata loads.
- **Addon Health Monitor & Circuit Breaker:** Tracks rolling latency and errors per addon, automatically pauses failing addons for 5 minutes after 3 consecutive failures so playback never stalls, and displays live status (`ms · OK` / `Paused`) in *Settings → Addons* with a 1-click reset.
- **Resilient HTTP layer:** Automatic retry with exponential backoff + `Retry-After` on transient GET failures, 16 MB response cap, and OOM-safe buffer growth.

---

## Core Features (Upstream Base)
- Seek previews on the seek bar for debrid and direct links
- Trakt integration: link with a code, scrobbling, Home rows, watched marks and Continue Watching
- Home, Discover, Library, Live TV/Sports and Search with your Stremio account's addons
- Home Studio (Classic, Cinema, Unfold layouts, Arrange rows, background trailers)
- Taste (Love / Like / Not for me) and *For you* shelf with mood pills
- Film collections in order, chapters, skip intro/recap, blurred spoilers for unwatched episodes
- Styled ASS/SSA subtitles, picture subtitles (PGS, VobSub, DVB), forced-only subtitles, sizes up to 300%
- Dolby Vision & on-TV DTS conversion, bundled torrent engine with optional USB cache & external torrent server support
- 28+ languages including Hungarian and RTL Arabic

## Compatibility
Developed and tested on LG webOS TVs (webOS 3 to 26, ARM). [More](docs/compatibility.md).

## Privacy
- Sign-in goes directly to Stremio; your credentials stay on the TV.
- Cloud Sync is optional, end-to-end encrypted (AES-256-GCM), and never syncs your Stremio `authKey`, passwords, or Trakt OAuth tokens.
- Device/crash reports can be toggled off in *Settings → About*.

## Troubleshooting & FAQ
- **The Homebrew Channel does not show an update:** check that the repository URL is `https://kbarni05.github.io/webos/apps.json`; the feed is updated with each release. Manual installs can use the latest `.ipk` from Releases.
- **Cloud Sync is stuck or reports a conflict:** open *Settings → Sync & Account → Cloud settings sync* – it shows the backend, revision and last sync time, and keeps local restore points. Retry with *Sync settings now*; a CAS conflict retries automatically and never overwrites a newer cloud copy.
- **Something goes wrong / playback problem:** *Settings → About → Report a bug / Share logs* asks what happened, seals the recent logs with device and playback context, and gives a code plus QR to open a prefilled issue. No personal data or typed text is included.
- **Kids profile:** Settings are locked in Kids mode and leaving it requires a parent profile with a PIN. Set a PIN on the parent profile in *Who's watching → Edit* before enabling Kids mode.
- **Fonts or translations:** UI fonts are under the SIL OFL 1.1 (see [assets/fonts/README.txt](assets/fonts/README.txt)). Hungarian strings can be checked locally with `python tools/check_i18n.py`.

## Development checks
```bash
python tools/check_i18n.py                      # Hungarian translation coverage + JSON validation
python tools/release_feed.py --help             # update the Homebrew Channel gh-pages feed
python tools/sync_shared.py --help              # compare/copy shared C sources with the Android fork
```
A ready GitHub Actions workflow is in `tools/ci-workflow.yml` (copy it to `.github/workflows/ci.yml`; note that pushing workflow files requires a GitHub token with the `workflow` scope).

## Credits & Upstream
- Forked from [stremio-origin/webos](https://github.com/stremio-origin/webos) — all credit for the original native C engine and UI architecture goes to the upstream authors.
- Interface sounds: [Interface Sounds](https://kenney.nl/assets/interface-sounds) by Kenney (CC0).
- Glass styling inspired by [liquid-glass-react](https://github.com/rdev/liquid-glass-react) by rdev.
- Torrents: modified [Nuvio Engine](https://github.com/NuvioMedia/nuvio-engine) (GPL-3.0).
- Country flags: [Twemoji](https://github.com/jdecked/twemoji) (CC-BY 4.0).
- UI fonts: Source Sans 3, IBM Plex Sans, Open Sans and Inter under the SIL Open Font License 1.1; see [assets/fonts/README.txt](assets/fonts/README.txt).

## Licence
GPL-3.0, see [LICENSE](LICENSE). Third-party components and licences: [third_party/licenses/README.txt](third_party/licenses/README.txt).

Provided as is, for personal use on devices you own.
