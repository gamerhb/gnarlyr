"""Extend a player extra.font with a fixed Devanagari akshara atlas.

The existing seven faces, bitmap data and language list are preserved. The atlas
is used by lyrics_panel.c only when the matching DVG1 marker is installed.
This is a bounded common-cluster renderer, not a general OpenType engine.
"""
import argparse
import json
import struct
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, features
from fontTools.ttLib import TTFont

import font_build
import glyph_pack as gp
import make_image
from lang_pack import fnv

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src/app/screens/devanagari_clusters.h"
MARKER = b"DVG1"
MARKER_OFFSET = 400
BASES = list(range(0x905, 0x93A)) + list(range(0x958, 0x960))
MATRAS = [0, 0x93E, 0x93F, 0x940, 0x941, 0x942, 0x943, 0x944,
          0x945, 0x947, 0x948, 0x949, 0x94B, 0x94C, 0x94D]
SUFFIXES = [0, 0x902, 0x901, 0x903]
PAIRS = [
    "क्त", "क्ष", "क्र", "क्ल", "ग्र", "घ्र", "च्छ", "ज्ज", "ज्ञ", "त्र",
    "त्त", "त्व", "द्ध", "द्य", "द्व", "द्र", "ध्र", "न्द", "न्ध", "न्न",
    "न्य", "प्र", "प्ल", "ब्र", "भ्य", "भ्र", "म्र", "र्क", "र्ग", "र्च",
    "र्ज", "र्ट", "र्त", "र्थ", "र्द", "र्ध", "र्न", "र्प", "र्म", "र्य",
    "र्व", "र्श", "र्ष", "र्स", "ल्ल", "व्य", "व्र", "श्च", "श्र", "ष्ट",
    "ष्ठ", "स्त", "स्थ", "स्म", "स्व",
]
SLOTS = (list(range(0xE300, 0xEE00)) + list(range(0xEF00, 0xF6C0))
         + list(range(0xF700, 0xF900)))
assert len(BASES) * len(MATRAS) * len(SUFFIXES) + len(PAIRS) * len(MATRAS) * 2 <= len(SLOTS)


def header_text():
    marks_prefix = "static const uint16_t DEV_MATRAS[DEV_MATRA_COUNT] = {"
    marks = (",\n" + " " * len(marks_prefix)).join(
        ", ".join(f"0x{c:04x}" for c in MATRAS[i:i+5]) for i in range(0, len(MATRAS), 5))
    entries = ["{" + ", ".join(f"0x{ord(c)-0x900:02x}" for c in (word[0], word[2])) + "}"
               for word in PAIRS]
    pairs = ",\n    ".join(", ".join(entries[i:i+6]) for i in range(0, len(entries), 6))
    return f"""#pragma once

#include <stdint.h>

enum {{
    DEV_BASE_COUNT = {len(BASES)},
    DEV_MATRA_COUNT = {len(MATRAS)},
    DEV_PAIR_COUNT = {len(PAIRS)}
}};

{marks_prefix}{marks}}};
static const uint8_t DEV_PAIRS[DEV_PAIR_COUNT][2] = {{
    {pairs}}};
"""


def glyphs():
    position = 0
    for base in BASES:
        for matra in MATRAS:
            for suffix in SUFFIXES:
                yield SLOTS[position], "".join(chr(c) for c in (base, matra, suffix) if c)
                position += 1
    for pair in PAIRS:
        for matra in MATRAS:
            for suffix in SUFFIXES[:2]:
                yield SLOTS[position], pair + "".join(chr(c) for c in (matra, suffix) if c)
                position += 1


def render_text(fonts, size, cp, value, ascent, descent):
    for pixels in range(size, 8, -1):
        font = fonts[pixels]
        left, upper, right, lower = font.getbbox(value, anchor="ls")
        advance = round(font.getlength(value))
        if right <= left or lower <= upper:
            return font_build.empty_glyph(cp, advance)
        if (right-left) * (lower-upper) > 1100:
            continue
        image = Image.new("L", (right-left, lower-upper), 0)
        ImageDraw.Draw(image).text((-left, -upper), value, font=font, anchor="ls", fill=255)
        levels = image.point(font_build.quantize_alpha)
        box = levels.getbbox()
        if box is None:
            return font_build.empty_glyph(cp, advance)
        crop = levels.crop(box)
        top = -(upper + box[1])
        if (crop.width * crop.height + 1) // 2 > gp.MAX_FACE_BITMAP or top > ascent or crop.height-top > descent:
            continue
        return font_build.GlyphImage(cp, crop.width, crop.height, left+box[0], top, advance,
                                     bytes(crop.getdata()))
    raise ValueError(f"cluster U+{cp:04X} could not fit glyph buffer")


def merge_face(blob, new):
    """Reuse packed bitmaps directly, avoiding a large unpack/repack of CJK glyphs."""
    fields, seed = gp.face_fields(blob)
    rows = {}
    for cp, w, h, left, top, advance, _, offset in gp.face_entries(blob, fields[4], fields[8], seed):
        rows[cp] = (w, h, left, top, advance, blob[offset:offset + (w*h+1)//2])
    for glyph in new:
        gp.check_glyph(glyph)
        if glyph.codepoint in rows:
            if glyph.codepoint >= 0xE000:
                raise ValueError(f"PUA slot U+{glyph.codepoint:04X} already used")
            continue
        rows[glyph.codepoint] = (glyph.width, glyph.height, glyph.left, glyph.top, glyph.advance,
                                 font_build.pack_nibbles(glyph.levels))
    codes = sorted(rows)
    meta = [font_build.GlyphImage(cp, *rows[cp][:5], []) for cp in codes]
    sectors, directories = gp.face_layout(len(codes))
    offset = (1+sectors+directories)*gp.SECTOR_BYTES
    data = b"".join(rows[cp][5] for cp in codes)
    firsts = codes[::gp.ENTRIES_PER_SECTOR]
    header = gp.face_header(meta, offset+len(data), firsts[::gp.DIRECTORY_ENTRIES])
    seed = fnv(header[:gp.HEADER_CHECK])
    body = b"".join(gp.directory_sectors(firsts, seed) + gp.index_sectors(meta, offset, seed))
    tail = bytes(gp.SECTOR_BYTES-gp.HEADER_BYTES) + body + data
    return header + struct.pack("<I", make_image.crc32(tail)) + tail


def build_face(args):
    index, blob, regular, bold, spec = args
    font_path = bold if "semibold" in spec["name"] else regular
    size = spec["size"]
    inter_path = ROOT / "assets/fonts" / spec["file"]
    ascent, descent = ImageFont.truetype(str(inter_path), size).getmetrics()
    fonts = {pixels: ImageFont.truetype(str(font_path), pixels, layout_engine=ImageFont.Layout.RAQM)
             for pixels in range(9, size+1)}
    with TTFont(font_path) as font:
        cmap = font.getBestCmap()
    raw = [(cp, chr(cp)) for cp in range(0x900, 0x980) if cp in cmap]
    wanted = raw + list(glyphs())
    result = [render_text(fonts, size, cp, value, ascent, descent) for cp, value in wanted]
    print(f"Face {index+1}: rendered {len(result)} Devanagari cells", flush=True)
    return merge_face(blob, result)


def build(base, regular, bold, output):
    if not features.check("raqm"):
        raise RuntimeError("Pillow must have RAQM/HarfBuzz support")
    if HEADER.read_text(encoding="utf-8") != header_text():
        raise RuntimeError("Generated cluster header is stale")
    original = base.read_bytes()
    rows, count = gp.extra_rows(original)
    if original[MARKER_OFFSET:MARKER_OFFSET+4] == MARKER:
        raise ValueError("Start from the original universal font, not a DVG1 pack")
    languages = [original[gp.EXTRA_LANGUAGES_OFFSET+i*8:gp.EXTRA_LANGUAGES_OFFSET+(i+1)*8]
                 .rstrip(b"\0").decode("ascii") for i in range(count)]
    config = json.loads((ROOT/"assets/fonts/glyph_pack.json").read_text())["faces"][:7]
    args = [(i, original[o:o+s], regular, bold, config[i]) for i, (o,s) in enumerate(rows)]
    if any(not b for _, b, *_ in args):
        raise ValueError("Base pack needs all seven faces")
    with ProcessPoolExecutor(max_workers=4) as pool:
        faces = list(pool.map(build_face, args))
    data = bytearray(gp.pack_extra_font(faces, languages))
    data[MARKER_OFFSET:MARKER_OFFSET+4] = MARKER
    struct.pack_into("<I", data, gp.CHECK_OFFSET, fnv(data[:gp.CHECK_OFFSET]))
    checked, codes = gp.read_extra_font(data)
    assert codes == sorted(languages)
    assert all(set(cp for cp, _ in glyphs()) <= set(face) for face in checked)
    if output.exists():
        raise FileExistsError(output)
    output.write_bytes(data)
    print(f"Verified seven faces; {len(data):,} bytes. Written to {output}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--header", action="store_true")
    parser.add_argument("--base", type=Path)
    parser.add_argument("--regular", type=Path)
    parser.add_argument("--bold", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.header:
        HEADER.write_text(header_text(), encoding="utf-8", newline="\n")
    else:
        if not all((args.base, args.regular, args.bold, args.output)):
            parser.error("--base, --regular, --bold and --output are required")
        build(args.base, args.regular, args.bold, args.output)


if __name__ == "__main__":
    main()
