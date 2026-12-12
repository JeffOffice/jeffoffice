#!/usr/bin/env python3
"""python3 tools/compare_pictures.py A B : tells whether two pictures, or two folders of pictures (.png, same relative names), differ.
Every band is compared, alpha too, from the decoded pixels (RGBA bytes) and the size; without Pillow, from the file bytes.
Never use ImageChops.difference(a, b).getbbox() on RGBA pictures: it looks at the alpha band only and says "same" when the colors differ.
Exit 0 when all are the same, 1 when any differs or is missing. As a module: differs(path_a, path_b) returns None or the reason."""
import os
import sys

try:
    from PIL import Image
except ImportError:
    Image = None


def differs(a, b):
    if Image is None:
        with open(a, "rb") as fa, open(b, "rb") as fb:
            return None if fa.read() == fb.read() else "bytes differ"
    with Image.open(a) as x, Image.open(b) as y:
        x, y = x.convert("RGBA"), y.convert("RGBA")
        if x.size != y.size:
            return "size %dx%d vs %dx%d" % (x.size + y.size)
        return None if x.tobytes() == y.tobytes() else "pixels differ"


def pngs(root):
    return sorted(os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs if f.endswith(".png"))


def main(a, b):
    if not os.path.isdir(a):
        why = differs(a, b)
        print("same" if why is None else "differs: " + why)
        return 0 if why is None else 1
    names = sorted(set(pngs(a)) | set(pngs(b)))
    same, bad = 0, []
    for n in names:
        pa, pb = os.path.join(a, n), os.path.join(b, n)
        why = "only in one folder" if not (os.path.exists(pa) and os.path.exists(pb)) else differs(pa, pb)
        if why is None:
            same += 1
        else:
            bad.append("%s\t%s" % (n, why))
    print("pictures same %d differ %d" % (same, len(bad)))
    for line in bad:
        print(line)
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1], sys.argv[2]))
