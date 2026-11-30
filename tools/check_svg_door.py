#!/usr/bin/env python3
"""Checks that the toolkit's SVG renderer is made in one place only.

The renderer reads an SVG in time that grows faster than the file and cannot be stopped (a gradient of 90,000 stops took 32 seconds, Nov 30, 2026), so every renderer made on bytes
a person can supply is made by jp::svg::openRenderer (libs/draw/core/svg.cpp), which scans the bytes against the limits first (libs/base/render/svgscan.h). A direct `QSvgRenderer name(...)`
or `std::make_shared<QSvgRenderer>` or `QSvgRenderer::load(` anywhere else fails this check, except the files in ALLOWED, which are fed only by the program's own generators (each with its reason).
A type alias or `using` that names the renderer class fails too (it would hide a renderer made under another name). A reader of pictures (QImageReader) reads an SVG by the same renderer: its
size() is taken through jp::svg::imageSizeOf where the bytes may be a person's SVG (see the list in the commit that made this check). A reader, image, icon, or pixmap made from a FILE PATH
(not from bytes in a device, and not from a compiled-in resource path that starts with ":/") would read an SVG there without the scan, so it fails unless the file is in PATH_READS.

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



# path -> why a picture class is made there from a file path (each is a path the program names itself, never an SVG a person supplied)
PATH_READS = {}

CLASSES = r"(?:QImageReader|QImage|QPixmap|QIcon)"
ALIAS = re.compile(r"\busing\s+\w+\s*=\s*[^;]*\bQSvgRenderer\b|\btypedef\b[^;]*\bQSvgRenderer\b")
FROM_PATH = [
    re.compile(r"\bQImageReader\s+\w+\s*[({]\s*([^;]*)"),
    re.compile(r"\bQImageReader\s*[({]\s*([^;]*)"),
    re.compile(r"\b" + CLASSES + r"\s+\w+\s*[({]\s*([^;]*)"),
    re.compile(r"\b(?:QImage|QPixmap|QIcon)\s*[({]\s*([^;]*)"),
    re.compile(r"make_(?:shared|unique)<" + CLASSES + r">\s*\(\s*([^;]*)"),
    re.compile(r"\bnew\s+" + CLASSES + r"\s*\(\s*([^;]*)"),
    re.compile(r"\b(?:QImage|QPixmap|QIcon)::(?:fromFile|load)\w*\s*\(\s*([^;]*)"),
    re.compile(r"\b(?:img|image|pix|pixmap|px|icon|reader|rd)\w*\s*(?:\.|->)\s*(?:load|setFileName)\s*\(\s*([^;]*)"),
]
PATHISH = re.compile(r"^(?:QStringLiteral\(|QLatin1String\(|QString\(|u?\"|[\w.:>-]*(?:[pP]ath|[fF]ile|[nN]ame|[uU]rl)\w*(?:\(\))?\s*[,)}])")
DECLARATION = re.compile(r"^(?:const\s+)?[A-Za-z_][\w:<>]*(?:\s*[&*]+\s*|\s+)\w+\s*[,)=]")


def path_reads(code: str) -> bool:
    for pattern in FROM_PATH:
        for match in pattern.finditer(code):
            arg = match.group(1).strip()
            if arg.startswith("&") or DECLARATION.match(arg) or re.match(r"^(?:QStringLiteral\(|QLatin1String\(|u?)\"?:/", arg):
                continue
            if "QImageReader" in match.group(0) and not arg.startswith(("&", ")", "}")) and re.match(r"^[\w\"(]", arg):
                return True
            if PATHISH.match(arg):
                return True
    return False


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
            for number, line in enumerate(text.splitlines(), 1):
                code = line.split("//")[0]
                if rel not in PATH_READS and path_reads(code):
                    found.append("%s:%d: a picture made from a file path: %s" % (rel, number, line.strip()))
                if "QSvgRenderer" not in code:
                    continue
                if ALIAS.search(code):
                    found.append("%s:%d: an alias of the renderer: %s" % (rel, number, line.strip()))
                if re.search(r"\bQSvgRenderer\s+\w+\s*[({]|\bQSvgRenderer\s*[({]|make_(?:shared|unique)<QSvgRenderer>|new\s+QSvgRenderer|\bQSvgRenderer\s+\w+\s*;", code):
                    found.append("%s:%d: %s" % (rel, number, line.strip()))
    for rel in list(ALLOWED) + list(PATH_READS):
        if not (ROOT / rel).exists():
            found.append("%s: listed in ALLOWED or PATH_READS, but not found" % rel)
    for line in found:
        print(line)
    if found:
        print("svg door: %d problem(s): make the renderer with jp::svg::openRenderer (libs/draw/core/svg.h)" % len(found))
        return 1
    print("svg door ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
