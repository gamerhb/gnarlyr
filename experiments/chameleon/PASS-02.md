# Pass 02 — native bridge and host baseline
Base archive: user's gnarlyr-main.zip, version 1.0.1; branch parent 2777bae825459030c1f24f9f51b9f74bc1b06e94.
Host Clang 17, Python 3.13.5, SDL simulator disabled. GCC 14 hit -Werror=type-limits in the upstream module guard (zero generated guard sets). Clang config and builds of test_player and test_app succeeded without upstream source edits. Direct test_player run: 119/119 passed. Full test_app run did not complete within the execution window; no pass claimed. ARM compiler and SDL2 development headers absent.
## Native bridge
native_theme maps the prototype palette to all 20 ThemeColors roles and calls existing clipped canvas primitives. State retains only palette and generation/mode, never a borrowed image pointer. Caller must increment generation on cover replacement/invalidation (including missing art); wiring that into CoverCache is still pending. Fallback copies the existing Theme. Dynamic mode leaves layout metrics and fonts alone, suppresses custom art callbacks and scene flags. Gradient tests use the actual native canvas, not an SVG simulation.
Run from experiments/chameleon:
```sh
clang -std=c11 -Wall -Wextra -Werror -pedantic -g -fsanitize=address,undefined \
  -I../../firmware/src/gfx/include -I../../firmware/src/ui/include \
  -I../../firmware/src/core/include chameleon.c native_theme.c test_native_theme.c \
  ../../firmware/src/gfx/canvas.c ../../firmware/src/gfx/color.c ../../firmware/src/gfx/rect.c \
  -o /tmp/native-cham && /tmp/native-cham
```
Observed: PASS: 324 native palette cases, 648 orientation renders, cache and fallback checks.
## Integration decisions
- Preserve legacy pack base indices 0–4 and external pack validation. Do not blindly expand APPEARANCE_THEME_COUNT without auditing settings codec, ThemeRuntime persisted base, pack parser, picker, translations and Companion.
- Prefer a native theme selection ID with a separately bounded pack base count. Restore original theme on deselect; use decoded artwork only when it belongs to current track/album. Hook cache generation at actual load/invalidation sites; do not sample on draw. Check redraw stamps after palette changes and ownership across overlays.
- Keep logo setting separate. Status bar state already supports logo=false and reclaims the slot; persistence and UI are pending.
- No production source or flashable image in this pass. Native adapter is not yet called by app or registered in the firmware build. Remaining: integrate theme selector/cache and validate app/overlay boundaries, then layouts/lyrics/visualizers, then hardware readiness.
