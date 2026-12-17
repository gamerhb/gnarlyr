# Pass 05 — shared lyrics and native LyricScope prototype
Base d7c2613a7581d2c218e3e653e71202ea4e86a910.

Refactored existing lyrics loading, CUE offset, line caching, manual scroll and playback following into LyricsPanel. Both the full-screen lyrics view and new Now Playing preset use the controller, with separate state per active view/module. Playing reuses its existing shuffle scratch union; compile-time assertion verifies no union size expansion from LyricsPanel. Source/module lists updated. No decoder or transport changes.

LyricScope style uses previously unused style value 5, preserving previous values and menu order; available in Display & text and Quick Settings. Old firmware will fall back to Cover for this style. Native portrait and landscape renderer uses existing decoded cover, title, artist, three lines of cached timed lyrics, current-line accent, original progress/times and playback badge. No-art and no-lyrics placeholders. No visualizer yet; typography and visualizer area still need refinement. Long lines currently ellipsized. The original full-screen lyric shortcut remains.

Host Clang/UBSan: test_app and test_settings built; settings suite 94/94 (run before final app-only test additions); focused app tests 4/4 (uppercase LRC playback and forward/back seek, no-lyrics fallback, portrait lowercase LRC, repeated Lyrics shortcut and hold Menu). Local test runner filtering was restored and not committed. Generated English string headers and browser catalogue updated by generator, translations pending; changed language layout hash means old external packs may require rebuilding.

Still unverified: all style-pair permutations, complete app suite, other orientations/text sizes, Chameleon+LyricScope visual acceptance, ARM module/code budgets, SDL and hardware. No flashable image. Next: native layout sizing/screenshot inspection, visualizer with 16 real FFT bands and oscilloscope, Studio Monitor/Hybrid using remaining style IDs, then validation.
