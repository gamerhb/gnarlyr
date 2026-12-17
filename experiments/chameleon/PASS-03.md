# Pass 03 — native Chameleon integration
Base: 2774542a2637eb164170f702233d810d86c144a9. No device flash.

Host Clang build: test_theme_runtime, test_player, test_app compiled. test_theme_runtime 27/27; test_player 119/119; six selected test_app cases passed (temporary local name filter in test runner, restored before commit). Includes new forced-light live selection, restart, real decoded cover, navigation, and no-art fallback. Full application suite, SDL simulator and ARM image/memory budget not yet validated.

The existing five pack base IDs remain unchanged. Three native theme selection IDs 5–7 are appended to picker after external packs; stored in existing theme.bin two-bank record only with zero UUID. Older firmware does not recognize these IDs; select an original theme before downgrading, and back up settings. Existing pack validation is unchanged. English names provisional; localization pending. No new pack format.

Chameleon consumes decoded cover pixels after Now Playing refresh, with a generation counter on load/invalidation. No extra cover file reads. Outside Now Playing, retains last palette while current track token and cover generation match; if they change, fallback until Now Playing loads the matching cover. Missing art uses Neon Noir. Gradient uses existing clipped canvas. The palette may be reapplied each step; extraction is cached for current token, generation and mode. Full-screen styles may use their own backgrounds.

Next: refine palette lifecycle and redraw consistency, named appearance sentinel, logo toggle (status byte is already packed), localization, explicit solid/gradient choice, same-album and offscreen track changes, and ARM budget. Three layouts, shared lyrics and visualizers still pending.