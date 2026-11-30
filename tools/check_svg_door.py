#!/usr/bin/env python3
"""Checks that the toolkit's SVG renderer is made in one place only.

The renderer reads an SVG in time that grows faster than the file and cannot be stopped (a gradient of 90,000 stops took 32 seconds, Nov 30, 2026), so every renderer made on bytes
a person can supply is made by jp::svg::openRenderer (libs/draw/core/svg.cpp), which scans the bytes against the limits first (libs/base/render/svgscan.h). A direct `QSvgRenderer name(...)`
or `std::make_shared<QSvgRenderer>` or `QSvgRenderer::load(` anywhere else fails this check, except the files in ALLOWED, which are fed only by the program's own generators (each with its reason).
A reader of pictures (QImageReader) reads an SVG by the same renderer: its size() is taken through jp::svg::imageSizeOf where the bytes may be a person's SVG (see the list in the commit that made this check).

    python3 tools/check_svg_door.py

Prints each place and exits 1, or prints "svg door ok" and exits 0.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

# path -> why a renderer is made there directly
ALLOWED = {
    "libs/draw/core/svg.cpp": "the door itself (openRenderer), and the part of an already-read drawing that paintOn draws in runs",
    "libs/draw/core/barcodeitem.cpp": "a barcode's own SVG, made by the program from the digits",
    "libs/shell/app/icons.cpp": "the program's own icons, from its compiled-in resources",
    "libs/shell/app/objects.cpp": "a chart's SVG, made by office::chartSvg from the chart",
    "libs/page/app/chartdesign.cpp": "a chart's SVG, made by chartSvg from the chart",
    "apps/crunch/core/sheetobjects.cpp": "a chart's SVG, made by chartSvg from the chart",
}




def main() -> int:
    found = []
    for folder in ("libs", "apps", "tools"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix not in (".cpp", ".h", ".mm") or not path.is_file():
                continue
            rel = path.relative_to(ROOT).as_posix()
            if rel in ALLOWED:
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            if "QSvgRenderer" not in text:
                continue
            for number, line in enumerate(text.splitlines(), 1):
                code = line.split("//")[0]
                if "QSvgRenderer" not in code:
                    continue
                if re.search(r"\bQSvgRenderer\s+\w+\s*[({]|\bQSvgRenderer\s*[({]|make_(?:shared|unique)<QSvgRenderer>|new\s+QSvgRenderer|\bQSvgRenderer\s+\w+\s*;", code):
                    found.append("%s:%d: %s" % (rel, number, line.strip()))
    for rel in ALLOWED:
        if not (ROOT / rel).exists():
            found.append("%s: listed in ALLOWED, but not found" % rel)
    for line in found:
        print(line)
    if found:
        print("svg door: %d problem(s): make the renderer with jp::svg::openRenderer (libs/draw/core/svg.h)" % len(found))
        return 1
    print("svg door ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
