# Pass 04 — logo preference and palette lifecycle
Base aa5064ac55b01979a980bd389725bab11ac56ed7.

Added Show logo as the final inline toggle in Settings > Display & text > Status bar. The hide flag occupies bit 5 in the second settings panel byte; the remaining reserved bit 7 is preserved. Zero means show the logo (default). Settings length and version unchanged. No theme-pack format changes. The shared header renderer removes the logo and reclaims room. Special USB prompt's independent logo-width estimate and boot branding are not changed. English string and generated headers/catalogue updated; translations pending. Older external language packs have a different layout hash and may need rebuilding. Older firmware ignores the new preference.

Chameleon uses existing player track/token instead of requesting full status every app step. When the token changes, existing cached artwork can be retained if a bounded metadata lookup confirms the same album (or the same track for track-specific art). No additional artwork decode/read. New album offscreen still uses fallback until matching cover loads.

Host Clang: settings 94/94, theme runtime 27/27, player 119/119; four focused app cases passed (logo persistence and reclaimed title area, battery readout, portrait header, live Chameleon including automatic same-album transition outside Now Playing and no-art fallback). Focused filtering was local only, not committed. No full suite, ARM image, memory budget, SDL or hardware validation. No device flashing.

Next: shared lyric controller and Now Playing layouts, with artwork and transport retained; actual spectrum and oscilloscope integration. Solid/gradient preference and new-album offscreen updates remain pending.
