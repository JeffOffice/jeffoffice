#!/usr/bin/env python3
"""python3 -I tools/test_compare_pictures.py : checks that compare_pictures.py sees one changed pixel, a changed block, a different size,
and a change in the alpha band, in files and in folders, and says "same" for equal pictures."""
import os
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare_pictures as c


def png(path, w, h, pixel=lambda x, y: (200, 30, 30, 255)):
    """A small RGBA PNG written without Pillow."""
    raw = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


class Compare(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def pair(self, w2=64, h2=48, pixel=lambda x, y: (200, 30, 30, 255)):
        a, b = os.path.join(self.dir, "a.png"), os.path.join(self.dir, "b.png")
        png(a, 64, 48)
        png(b, w2, h2, pixel)
        return a, b

    def test_equal(self):
        self.assertIsNone(c.differs(*self.pair()))

    def test_one_pixel(self):
        self.assertIsNotNone(c.differs(*self.pair(pixel=lambda x, y: (201, 30, 30, 255) if (x, y) == (10, 7) else (200, 30, 30, 255))))

    def test_block(self):
        self.assertIsNotNone(c.differs(*self.pair(pixel=lambda x, y: (0, 0, 0, 255) if 20 <= x < 40 and 10 <= y < 30 else (200, 30, 30, 255))))

    def test_size(self):
        self.assertIsNotNone(c.differs(*self.pair(w2=65)))
        self.assertIsNotNone(c.differs(*self.pair(h2=47)))

    def test_alpha(self):
        self.assertIsNotNone(c.differs(*self.pair(pixel=lambda x, y: (200, 30, 30, 254) if (x, y) == (3, 3) else (200, 30, 30, 255))))

    def test_color_with_alpha_kept(self):
        """The case the bad call missed: only the colors change, alpha stays 255."""
        self.assertIsNotNone(c.differs(*self.pair(pixel=lambda x, y: (10, 200, 30, 255))))

    def test_folders(self):
        a, b = os.path.join(self.dir, "fa"), os.path.join(self.dir, "fb")
        for d in (a, b):
            os.makedirs(os.path.join(d, "w"))
            png(os.path.join(d, "w", "1.png"), 8, 8)
            png(os.path.join(d, "w", "2.png"), 8, 8)
        self.assertEqual(c.main(a, b), 0)
        png(os.path.join(b, "w", "2.png"), 8, 8, lambda x, y: (0, 0, 0, 255) if (x, y) == (1, 1) else (200, 30, 30, 255))
        self.assertEqual(c.main(a, b), 1)
        png(os.path.join(b, "w", "2.png"), 8, 8)
        png(os.path.join(b, "w", "3.png"), 8, 8)
        self.assertEqual(c.main(a, b), 1)

    def rgba(self, path):
        png(path, 8, 8)
        return path

    def folders(self, names_a, names_b):
        a, b = os.path.join(self.dir, "ga"), os.path.join(self.dir, "gb")
        for d, names in ((a, names_a), (b, names_b)):
            os.makedirs(d)
            for n in names:
                png(os.path.join(d, n), 8, 8)
        return a, b

    def test_empty_folders_compare_nothing(self):
        self.assertEqual(c.main(*self.folders([], [])), 2)

    def test_other_files_only_compare_nothing(self):
        a, b = self.folders([], [])
        for d in (a, b):
            open(os.path.join(d, "notes.txt"), "w").close()
        self.assertEqual(c.main(a, b), 2)

    def test_upper_case_extension_is_compared(self):
        a, b = self.folders(["1.PNG", "2.Png"], ["1.PNG", "2.Png"])
        self.assertEqual(c.main(a, b), 0)
        png(os.path.join(b, "2.Png"), 8, 8, lambda x, y: (0, 0, 0, 255))
        self.assertEqual(c.main(a, b), 1)

    def test_one_side_only_fails_unless_allowed(self):
        a, b = self.folders(["1.png", "2.png"], ["1.png"])
        self.assertEqual(c.main(a, b), 1)
        self.assertEqual(c.main(b, a), 1)
        self.assertEqual(c.main(a, b, allow_one_sided=True), 0)

    def test_pictures_on_one_side_only_compare_nothing(self):
        a, b = self.folders(["1.png"], [])
        self.assertEqual(c.main(a, b), 2)
        self.assertEqual(c.main(a, b, allow_one_sided=True), 2)

    def test_size_and_mode_differ(self):
        a, b = os.path.join(self.dir, "s.png"), os.path.join(self.dir, "t.png")
        png(a, 8, 8)
        png(b, 8, 9)
        self.assertIsNotNone(c.differs(a, b))
        if c.Image is not None:
            c.Image.new("RGB", (8, 8), (200, 30, 30)).save(b)
            self.assertIsNotNone(c.differs(self.rgba(a), b))
            c.Image.new("L", (8, 8), 90).save(a)
            c.Image.new("RGB", (8, 8), (90, 90, 90)).save(b)
            self.assertIsNotNone(c.differs(a, b))


if __name__ == "__main__":
    unittest.main()
