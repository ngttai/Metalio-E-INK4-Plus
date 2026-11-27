#!/usr/bin/env python3
"""Replace Latin glyphs in an EFNT fontpack with a Vietnamese-capable font.

CJK, emoji and math glyphs stay untouched. For each UI variant the script
re-renders every Latin/punctuation code point already in the pack, plus the
full Vietnamese set, from the given TTF (default: Be Vietnam Pro).

Example:
  .venv/bin/python merge_latin_into_fontpack.py \\
    --base fonts/MiSans-Mixed/fonts_misans_25_30.fontpack \\
    --variant-map "25:2=../ttf-fonts/BeVietnamPro/BeVietnamPro-Regular.ttf,30:2=../ttf-fonts/BeVietnamPro/BeVietnamPro-Regular.ttf,30:4=../ttf-fonts/BeVietnamPro/BeVietnamPro-SemiBold.ttf" \\
    -o ../../main/assets/fonts/font.fontpack --verify
"""

from __future__ import annotations

import argparse
from pathlib import Path

from build_fontpack import make_key, render_glyph, verify_fontpack, write_fontpack
from merge_emoji_into_fontpack import load_fontpack_items

# Code point ranges treated as "Latin" and taken from the new font when it has them.
LATIN_RANGES = [
    (0x0020, 0x024F),  # Basic Latin, Latin-1, Latin Extended-A/B
    (0x0300, 0x036F),  # Combining diacritical marks
    (0x1E00, 0x1EFF),  # Latin Extended Additional (Vietnamese)
    (0x2000, 0x206F),  # General punctuation
    (0x20A0, 0x20CF),  # Currency symbols
]

# Vietnamese letters and tone marks that must exist after the merge.
VIETNAMESE_CPS = (
    [ord(c) for c in "ĂăÂâĐđÊêÔôƠơƯưĨĩŨũ"]
    + list(range(0x00C0, 0x00FF + 1))  # À Á Â Ã È É Ê Ì Í Ò Ó Ô Õ Ù Ú Ý ...
    + list(range(0x1EA0, 0x1EF9 + 1))  # Ạ ... ỹ
    + [0x0300, 0x0301, 0x0303, 0x0309, 0x0323]  # combining grave, acute, tilde, hook, dot below
    + [0x20AB]  # ₫
)


def is_latin(cp: int) -> bool:
    return any(lo <= cp <= hi for lo, hi in LATIN_RANGES)


def parse_variant_map(spec: str) -> dict[tuple[int, int], Path]:
    out: dict[tuple[int, int], Path] = {}
    for part in spec.split(","):
        var, ttf = part.split("=", 1)
        size, bpp = var.split(":")
        out[(int(size), int(bpp))] = Path(ttf)
    return out


def main() -> None:
    ap = argparse.ArgumentParser(description="Replace Latin glyphs in an EFNT fontpack")
    ap.add_argument("--base", type=Path, required=True, help="source fontpack")
    ap.add_argument("--variant-map", required=True, help="'size:bpp=font.ttf,...'")
    ap.add_argument("-o", "--output", type=Path, required=True)
    ap.add_argument("--verify", action="store_true")
    args = ap.parse_args()

    import freetype

    variants = parse_variant_map(args.variant_map)
    items = load_fontpack_items(args.base)
    by_key = {g.key: g for g in items}
    print(f"base items={len(items)}")

    for (size, bpp), ttf in variants.items():
        face = freetype.Face(str(ttf))
        face.set_pixel_sizes(0, size)
        existing = {g.codepoint for g in items if g.size == size and g.bpp == bpp and is_latin(g.codepoint)}
        wanted = sorted(existing | set(VIETNAMESE_CPS))
        replaced = added = kept = 0
        for cp in wanted:
            g = render_glyph(face, cp, size, bpp)
            if g is None:
                kept += 1  # new font lacks it: keep the old glyph if any
                continue
            key = make_key(cp, size, bpp)
            if key in by_key:
                replaced += 1
            else:
                added += 1
            by_key[key] = g
        missing = [cp for cp in VIETNAMESE_CPS if make_key(cp, size, bpp) not in by_key]
        print(f"{size}@{bpp} {ttf.name}: replaced={replaced} added={added} kept_old={kept}")
        if missing:
            raise SystemExit(f"{size}@{bpp} still missing: " + " ".join(f"U+{c:04X}" for c in missing))

    merged = list(by_key.values())
    write_fontpack(merged, args.output)

    if args.verify:
        samples = [(cp, s, b) for (s, b) in variants for cp in (0x0041, 0x1EA4, 0x01B0, 0x0111, 0x4E2D)]
        present = {g.key for g in merged}
        verify_fontpack(args.output, [s for s in samples if make_key(*s) in present])

    print(f"DONE items={len(merged)} size={args.output.stat().st_size} bytes")


if __name__ == "__main__":
    main()
