#!/usr/bin/env python3
"""Makes the font Skyrim Together's menus and name tags use look like Enderal's.

Skyrim Together loads one font file for its menus and its name tags, UI/assets/futura-condensed-medium.otf. This writes
Dumbledor 3 Thin under that name, with that font's text width and line metrics: the menus' layout is made for it, and
Dumbledor is a good deal smaller at the same size. The letters themselves aren't changed.

    python3 -I tools/make_str_font.py <Dumbledor 3 Thin.ttf> <Skyrim Together's futura-condensed-medium.otf>

Needs fontTools.
"""
import sys
from pathlib import Path

from fontTools.ttLib import TTFont

OUT = Path(__file__).resolve().parent.parent / "mod/SkyrimTogetherReborn/UI/assets/futura-condensed-medium.otf"
SAMPLE = "Reveal players Connect to server Party settings Disconnect 0123456789"


def width(font):
    cmap, metrics = font.getBestCmap(), font["hmtx"]
    return sum(metrics[cmap[ord(c)]][0] for c in SAMPLE) / font["head"].unitsPerEm


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    font, model = TTFont(sys.argv[1]), TTFont(sys.argv[2])

    # Fewer units per em: every letter gets bigger by the same factor.
    font["head"].unitsPerEm = round(font["head"].unitsPerEm * width(font) / width(model))
    scale = font["head"].unitsPerEm / model["head"].unitsPerEm
    for table, names in {
        "hhea": ("ascent", "descent", "lineGap"),
        "OS/2": ("sTypoAscender", "sTypoDescender", "sTypoLineGap", "usWinAscent", "usWinDescent"),
    }.items():
        for name in names:
            setattr(font[table], name, round(getattr(model[table], name) * scale))

    OUT.parent.mkdir(parents=True, exist_ok=True)
    font.save(OUT)
    print(f"{OUT}: {font['head'].unitsPerEm} units per em, width {width(font):.2f} (model {width(model):.2f})")


if __name__ == "__main__":
    main()
