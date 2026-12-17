# Upstream Sync & Modularity Guide

This fork stays cleanly separable from upstream (`stremio-origin/webos` and `stremio-origin/android-phone`) by isolating fork features into dedicated modules and keeping upstream files lean.

## Architecture: Fork-Isolated Modules
New features live in standalone files rather than growing upstream monoliths:
- `src/core/ai.c` / `.h` — BYOK AI assistant (shared, identical across webOS & Android)
- `src/core/setsync.c` / `.h` — E2EE Google Drive Cloud Sync + TV ↔ Phone Handoff (shared)
- `src/core/mkvpeek.c` / `.h` — 1-shot 64 KB MKV Header Peek (`src/core/mkvsubs.c` stays 100% upstream)
- `src/ui/ambient.c` / `.h` — Unified Cinema Ambient Light Engine (shared webOS + Android Phone)
- `src/screens/xray_tv.c` / `.h` — X-Ray 2.5 TV Hub overlay (webOS)
- `src/phone/xray_phone.c` / `.h` — X-Ray 2.5 Phone panel (Android Phone)

## Routine Upstream Check
Run before starting a merge or a release cycle:

```bash
# webOS repo
python tools/upstream_audit.py --fetch --other ../android-phone

# Android Phone repo
python tools/upstream_audit.py --fetch --other ../webos
```

The audit reports:
1. Incoming upstream commits and exact file-level conflict risk overlap.
2. Fork isolation ratio (% of fork code in standalone modules vs modified upstream files).
3. Complexity guard for large `.c` files (`> 1500` lines).
4. Byte-for-byte parity of shared modules between webOS and Android Phone.

## Safe Upstream Merge Checklist
1. Run `python tools/upstream_audit.py --fetch` and inspect any `[HIGH]` / `CONFLICT RISK` files.
2. Merge on a temporary branch (`git checkout -b merge/upstream-YYYYMMDD` then `git merge origin/main` on webOS or `git merge upstream/main` on Android Phone).
3. On Android Phone, confirm `src/main.c` preserves the `#ifdef SB_PHONE` real-time frame clock (enforced by `tools/phone/build.sh`).
4. Run `python tools/check_i18n.py` (must report `0` missing Hungarian keys) and build with 0 compiler warnings.
5. Keep fork-only release files (`pkg/appinfo.json`, `android-phone/app/build.gradle`, `assets/whatsnew*.json`, `CHANGELOG.md`, `README.md`, `tools/release_feed.py`) out of `pr/full-feature-suite`.
