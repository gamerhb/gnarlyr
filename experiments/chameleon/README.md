# Chameleon experiment (V0.1–0.2)
Baseline: ede5595fd6497bba45214038ec6412314cd79508 (identity 1.0.1).
Standalone prototype, GPL-3.0-or-later. Not firmware, not a theme pack, not flashable.
Run from this directory:
```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -g chameleon.c test_chameleon.c -o /tmp/cham-test
/tmp/cham-test
```
Local host tests: 24 solid and 3000 seeded randomized palette cases; check gradient contrast and invalid inputs. No full upstream build or hardware test yet.
## Requirements
- Chameleon is an independently selectable native theme; Adaptive, Light, Dark; solid/gradient. Normal themes unchanged. Missing art falls back to normal theme.
- Separate Now Playing presets: LyricScope Studio, Chameleon Hybrid, Studio Monitor. Both orientations. Persistent artwork, synchronized lyrics, spectrum/oscilloscope and transport.
- Add Show logo toggle, default on; reclaim header space when disabled.
- No modifications to bootloader, audio drivers, codecs or storage drivers.
## Integration gates
1. Build unchanged upstream dev preset, run ctest, capture native simulator baseline and inspect module/stack budgets.
2. Verify cover cache Image layout and lifetime. Extract once per changed art/mode, bounded workspace; no artwork reads during draw.
3. Add native theme selection preserving serialized theme IDs, .gtheme compatibility, Companion and rollback. Map roles with contrast checks. Initially dynamic Now Playing only; expand scope later.
4. Use clipped row fills, no full framebuffer. Reuse playback transport, lyric sidecars, FFT data (16 bands, 100 ms). Check module ownership before refactor.
5. Add layouts and logo toggle with compatible persistence and fallback.
6. Native, emulator, audio stress and memory tests; recovery preparation before any experimental device image. Do not flash until reviewed.
See upstream site/build.html, docs/theme-format.md, firmware/docs/architecture.md.
