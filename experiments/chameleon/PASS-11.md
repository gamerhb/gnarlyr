# Pass 11 — broad native regression and upstream conventions

Base cd066dd61f16840065f3ffd8e7ff1424bbd2dd0f. All changed source blobs match local files.

## Changes
Use catalogue IDs for Chameleon theme names; regenerate English headers and web catalogue. Shorten the on-device Chameleon Hybrid preset label to Hybrid (large portrait choice menu previously truncated it); update diagnostic label mapping. Existing style IDs unchanged. Move non-user-facing .lrc allowlist entry to shared lyrics controller. Remove comments from firmware files per upstream lint, keeping architectural explanations in pass reports. Add explicit double casts to upstream EQ test expressions to satisfy local Clang -Wenum-float-conversion, no EQ runtime changes. Update full Quick Settings style inventory and selection tests, module transition wraparound test, language menu traversal including the added settings. No reduced coverage or disabled assertions.

## Results
- Full native target build completed with Clang/UBSan, device and SDL disabled. A broad CTest run excluding test_app: 328/342 passed initially. Ten failing entries subsequently pass after corrections: app modules, Quick Settings (31/31), seven official language title suites, pseudo language. Pseudo-language run passed after navigation correction before final shorter Hybrid label; nine other affected entries rerun after the shorter label, all passed.
- Unfiltered test_app rebuilt on final source: 535/535 passed, no temporary filter.
- Python hardware-check utility 26/26 passed after matching Hybrid label.
- Firmware comment, literal, identity and unserviced-delay checks pass. Language generator freshness checks pass locally without clang-format. Full pinned generation check pending.
- Four broad entries remain: art_codec_bench needs arm-none-eabi-gcc; wma_reference lacks Unicorn; wma_windows_up_to_date lacks clang-format; test_usb_screen 45/46, landscape three-hint footer assertion. Independently compiled untouched user-provided upstream archive with matching host settings: same exact USB footer failure, 45/46. Leave upstream USB behavior unchanged.
- Across initial and targeted reruns, 338 of 342 broad entries have passed (339 of 343 including the full app entry); not a clean single run of the final entire suite.

## Release gate
No push workflow runs were available for the base commit. Upstream CI triggers pushes on main only and supports manual dispatch. Fork Actions must be enabled and CI dispatched on chameleon-dev (or an equivalent branch CI check). Local ARM compiler download failed on DNS; no verified device image, ARM memory budget, real performance, emulator upgrade/rollback, desktop Companion or hardware acceptance yet. No flashing. Preserve official main and updater/storage compatibility; review any future upstream changes. Next pass should use actual ARM CI evidence before increasing resource usage.
