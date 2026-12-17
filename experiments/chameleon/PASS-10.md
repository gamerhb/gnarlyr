# Pass 10 — Gnarlyr compatibility gate

Base: 9d9372baea2214f0d7f4f40718b4c90c8830fba9. Original upstream main checked at ede5595fd6497bba45214038ec6412314cd79508 (1.0.1 source); fork main matches this original base and is unchanged.

## Changes

- Restore dedicated upstream full-screen lyrics test compilation through a read-only accessor for the module-owned shared controller. Keep original scroll, CUE timing, file-failure and re-entry assertions.
- Update upstream settings layout coverage to account for the two added Display & text rows and inline logo toggle; exercise logo through the existing debug choice API without modifying unrelated status flags.
- Correct echo_hw_check.py diagnostic settings restoration to read all three Now Playing style bits, including the third bit in the second extension; cover all eight style labels and short legacy input.
- Isolate each paused style transition in the existing all-style-pair app test. Expanded matrix previously crossed Gnarlyr's intentional 30-second pause-release timeout. Do not change or disable the timeout.

## Validation

Host Clang/UBSan, SDL and ARM disabled: 17/17 selected CTest targets passed: test_theme_pack, test_theme_palette, test_lyrics_screen, test_settings_backup, test_library_store, test_stores, test_screen_modules, test_portrait_settings_layout, test_mixtape_store, test_app_language, test_usb_chooser, theme_pack_tool, test_settings, test_player, test_theme_runtime, test_audio_visual, test_meter_now_playing. Dedicated lyrics 9/9 and portrait settings 21/21. Focused test_app 18/18 including all 56 directed distinct style pairs while playing and again while paused, existing theme preview/fallback, lyrics, Chameleon, logo, background, and visualizer regressions. Full test_app runner was temporarily filtered locally and restored before source hashing. Python tests.test_echo_hw_check 26/26. Exact uploaded source blobs matched locally tested hashes.

## Compatibility contract and limits

Preserve firmware identity, .gnarlyr data directory, updater image name, original five built-in and external pack base IDs, library/playlist/cover formats, existing playback settings and controls. No bootloader, USB/storage driver, decoder or updater code changes. Existing theme pack tool and storage tests pass; no promise that every third-party pack has been individually tested. New optional settings use reserved fields in the original checksummed settings record, not a new file size; future upstream use of those fields may need migration. Earlier firmware may fall back to Cover for new layout IDs; select original theme and original style and back up settings before downgrading. Old external language packs need regeneration against the changed catalogue. Official desktop Companion source is private; actual desktop USB detection, installation and update workflow have not been tested. Preserve ordinary theme/music file compatibility, but do not treat this fork as an official upstream release or automatically install upstream updates over it. An official update could overwrite the custom features.

## Required before device use

Run upstream CI manually on chameleon-dev in this fork (Actions > CI > Run workflow > chameleon-dev; enable Actions on fork if needed). The existing pipeline checks generated data, ARM image budgets, native and emulator regressions, and produces a build artifact; it is not hardware approval. No local ARM toolchain, no full regression suite or physical device testing yet. Need exact-image upgrade/rollback proof with installed baseline, overlay/resident/stack budgets, recovery preparation, measured playback/CPU/underrun performance and owner approval before any flash. Do not publish or install an image just because host checks pass. Keep upstream main pristine and audit future upstream changes against the reserved preference bits and new language IDs.
