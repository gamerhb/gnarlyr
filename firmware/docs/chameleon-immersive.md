# Chameleon Immersive: development passes 20–31

Immersive retains the 222 × 222 cached large cover and hides the ordinary status
header. Display settings independently select scene (Mandala, Orbital,
Constellation, Spectrum, Wave, Off, Multi Wave), lyric presentation (Classic Focus, Flow,
Chameleon, Kinetic Type, Off), and motion (Warp, Pulse, Off). The spectrum values and
waveform come from the existing audio visual sample path; no decoder changes.
Multi Wave shows distinct left, mono mix and right audio traces in three lanes.
The single Wave retains its original mono trace.
Warp uses three discrete font-size steps, not interpolated zoom or word timing.
Pulse uses a smoothed band-energy threshold. Kinetic splits the current line
near its midpoint at a space when the two phrases fit. Flow caches two extra
context lines and reduces the context count when layout space is constrained.
Metadata occupies the first four rows; stream details scroll if needed.
No lyric placeholder is drawn in Immersive.

The existing Chameleon gradient endpoints from the previous pass are retained.
Scene strokes use the native 0–15 alpha range. The artwork remains vivid even
with lyrics enabled; only the current lyric receives a one-pixel glyph-shaped
halo, sampled from the backdrop at the row center. Context lyrics are drawn
without masking. Wave and Spectrum have thicker strokes with lyrics hidden. Setting
Immersive lyrics to Off suppresses the lyrics independent of the scene, and
allows scenes to render at stronger opacity. The dedicated lyrics reader and
other Now Playing layouts remain unchanged. The scene and lyrics share a
clipped region and the progress/times remain separate. These aesthetics
and the device rendering cost require physical hardware validation.

Settings use the previously reserved Chameleon preferences marker. Version 1
remains readable and is written when the additional settings are default.
The high bit in the former version byte announces version 2 packed options:
scene in bits 0–2, lyrics in bits 3–4, motion in bits 5–6. Legacy preference flags
are preserved; bit 5 of the flags byte selects lyrics Off. The other four
lyric options keep their existing encoding. Multi Wave uses the next scene
value (6); Off retains value 5. Firmware predating these flags
may not recognize the marker with lyrics Off or Multi Wave and can fall back
to Hybrid when downgraded. Keep a backup of settings before a downgrade.

## Hindi and Marathi lyric text

The device's bitmap renderer has no general OpenType shaping engine. The DVG1
atlas is a bounded experiment: a desktop RAQM/HarfBuzz renderer pre-shapes
common vowels, consonant/vowel/mark combinations and 55 selected conjuncts in
seven sizes/weights. The 5,310 reserved private-use slots are generated from the
same table used by the device. The lyric cache maps recognized UTF-8 clusters
to the corresponding cells only when the DVG1 marker is installed at byte 400
of the extended extra.font header. The file's existing validated header checksum
includes this marker. LRC files and their timestamps are not modified. Korean,
Japanese and all other non-Devanagari source bytes are unchanged.

The atlas does not support every possible conjunct or variation; unsupported
sequences can retain visible viramas or imperfect combining marks. It does not
translate menus or shape song/artist metadata. Do not install this optional
font pack without backing up the existing pack. Use the source build that
recognizes DVG1. The previous universal pack can be restored without changing
music or its LRC files.

Build the atlas with tools/devanagari_font.py and a seven-face original
extra.font plus the Noto Sans Devanagari Regular/Bold fonts. The supplied
original universal pack was compared with the new pack entry-by-entry: all
44,045 original glyphs per face were preserved exactly. A C reader checked
49,483 glyphs per face across all seven faces.

Local checks: settings round trips (including all 72 scene/style/motion
combinations), 54 layout cases, C syntax checks and common Devanagari mappings.
The complete ARM firmware size/test gate and physical playback remain pending.
