#!/usr/bin/env python3
"""python3 tools/compare_pictures.py A B : tells whether two pictures, or two folders of pictures (.png, same relative names), differ.
Every band is compared, alpha too, from the decoded pixels (RGBA bytes) and the size; without Pillow, from the file bytes.
Never use ImageChops.difference(a, b).getbbox() on RGBA pictures: it looks at the alpha band only and says "same" when the colors differ.
Extensions match in any case (.png, .PNG). A different size or mode counts as different.
Exit 0 when all are the same, 1 when any differs or is in one folder only (--allow-one-sided lists those but does not fail on them),
2 when nothing was compared (no pictures on either side, or none on both sides). As a module: differs(path_a, path_b) returns None or the reason."""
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
        if x.size != y.size:
            return "size %dx%d vs %dx%d" % (x.size + y.size)
        if x.mode != y.mode:
            return "mode %s vs %s" % (x.mode, y.mode)
        x, y = x.convert("RGBA"), y.convert("RGBA")
        return None if x.tobytes() == y.tobytes() else "pixels differ"


def pngs(root):
    return sorted(os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs if f.lower().endswith(".png"))


def main(a, b, allow_one_sided=False):
    if not os.path.isdir(a):
        why = differs(a, b)
        print("same" if why is None else "differs: " + why)
        return 0 if why is None else 1
    names = sorted(set(pngs(a)) | set(pngs(b)))
    same, bad, one = 0, [], []
    for n in names:
        pa, pb = os.path.join(a, n), os.path.join(b, n)
        if not (os.path.exists(pa) and os.path.exists(pb)):
            one.append("%s\tonly in %s folder" % (n, "the first" if os.path.exists(pa) else "the second"))
            continue
        why = differs(pa, pb)
        if why is None:
            same += 1
        else:
            bad.append("%s\t%s" % (n, why))
    print("pictures same %d differ %d only in one folder %d" % (same, len(bad), len(one)))
    for line in bad + one:
        print(line)
    if same + len(bad) == 0:
        print("NOTHING COMPARED: no picture is in both folders (looked for .png in any case); this is not a result of 'same'")
        return 2
    return 1 if bad or (one and not allow_one_sided) else 0


if __name__ == "__main__":
    args = [x for x in sys.argv[1:] if x != "--allow-one-sided"]
    if len(args) != 2:
        sys.exit(__doc__)
    sys.exit(main(args[0], args[1], len(args) != len(sys.argv) - 1))
