#!/usr/bin/env python3
"""The menu bar status item's template image is reproducible and a template.

[[BPR-1250]], redrawn by [[BPR-1271]]. The committed 18 x 18 and 36 x 36 images must be exactly what
``scripts/dif_status_item_template.py`` makes from the accepted neutral master,
and each must be black with alpha: AppKit reads a template image's alpha and
nothing else, so any colour is a mistake the menu bar would hide.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT / "scripts"))

import dif_assets  # noqa: E402
import dif_status_item_template as template  # noqa: E402


def _image(size: int, pixel: tuple[int, int, int, int], glyph: tuple[int, int, int, int] | None = None) -> bytes:
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            inside = glyph is not None and size // 4 <= x < size * 3 // 4 and size // 4 <= y < size * 3 // 4
            pixels += bytes(glyph if inside else pixel)
    return dif_assets.encode_png(dif_assets.RgbaImage(size, size, bytes(pixels)))


def _ink_margins(size: int, alphas: bytes) -> dict[str, int]:
    """Empty rows and columns on each side of an image's ink (any alpha above zero)."""
    rows = [y for y in range(size) if any(alphas[y * size : (y + 1) * size])]
    columns = [x for x in range(size) if any(alphas[y * size + x] for y in range(size))]
    return {"top": rows[0], "bottom": size - 1 - rows[-1], "left": columns[0], "right": size - 1 - columns[-1]}


class StatusItemTemplateTests(unittest.TestCase):
    def test_committed_images_are_the_recipe_and_templates(self) -> None:
        template.check()

    def test_each_size_is_black_with_alpha_and_has_a_glyph(self) -> None:
        for size, name in template.OUTPUTS.items():
            image = dif_assets.decode_png_bytes((template.OUTPUT_ROOT / name).read_bytes(), name)
            self.assertEqual((image.width, image.height), (size, size))
            alphas = image.pixels[3::4]
            self.assertEqual(set(image.pixels[0::4]) | set(image.pixels[1::4]) | set(image.pixels[2::4]), {0})
            self.assertIn(0, alphas)
            self.assertIn(255, alphas)

    def test_the_2x_ink_is_centred_within_one_pixel(self) -> None:
        # AppKit centres the image in the status item, so the ink must sit
        # centred in the image: empty rows above and below, and empty columns
        # left and right, differ by at most one pixel ([[BPR-1271]]).
        size = 36
        image = dif_assets.decode_png_bytes((template.OUTPUT_ROOT / template.OUTPUTS[size]).read_bytes(), "36")
        margins = _ink_margins(size, image.pixels[3::4])
        self.assertLessEqual(abs(margins["top"] - margins["bottom"]), 1, margins)
        self.assertLessEqual(abs(margins["left"] - margins["right"]), 1, margins)

    def test_control_a_glyph_two_pixels_off_centre_is_caught(self) -> None:
        size = 36
        alphas = bytearray(size * size)
        for y in range(4, 28):  # 4 empty rows above, 8 below
            for x in range(6, 30):
                alphas[y * size + x] = 255
        margins = _ink_margins(size, bytes(alphas))
        self.assertEqual(margins, {"top": 4, "bottom": 8, "left": 6, "right": 6})

    def test_control_a_coloured_glyph_is_refused(self) -> None:
        coloured = _image(18, (0, 0, 0, 0), (120, 80, 200, 255))
        with self.assertRaisesRegex(template.TemplateError, "colour"):
            template.validate(18, coloured)

    def test_control_the_wrong_size_is_refused(self) -> None:
        with self.assertRaisesRegex(template.TemplateError, "is 36 x 36"):
            template.validate(18, (template.OUTPUT_ROOT / template.OUTPUTS[36]).read_bytes())

    def test_control_an_empty_image_is_refused(self) -> None:
        with self.assertRaisesRegex(template.TemplateError, "covers"):
            template.validate(18, _image(18, (0, 0, 0, 0)))

    def test_control_a_head_without_its_five_features_is_refused(self) -> None:
        side = 30
        dark = [bytearray(side) for _ in range(side)]
        for y, x in ((2, 2), (2, 27), (12, 5), (12, 24)):
            dark[y][x] = 1
        with self.assertRaisesRegex(template.TemplateError, "fewer than five"):
            template._features(dark)
        dark[3][2] = 1  # the fifth piece sits at the edge, not between the patches
        dark[25][1] = 1
        with self.assertRaisesRegex(template.TemplateError, "not the nose"):
            template._features(dark)

    def test_control_a_changed_byte_is_not_the_recipe(self) -> None:
        committed = (template.OUTPUT_ROOT / template.OUTPUTS[18]).read_bytes()
        self.assertEqual(committed, template.render(18))
        image = dif_assets.decode_png_bytes(committed, "18")
        pixels = bytearray(image.pixels)
        pixels[3] ^= 0xFF
        changed = dif_assets.encode_png(dif_assets.RgbaImage(18, 18, bytes(pixels)))
        self.assertNotEqual(changed, template.render(18))


if __name__ == "__main__":
    unittest.main()
