#!/usr/bin/env python3
"""Derive the macOS menu bar status item's template image from Dif's art.

The status item shows Dif's head as a template image: black with alpha, so
macOS draws it in the menu bar's own colour for light, dark and highlighted
bars. This script is the only way those bytes are made. It reads the accepted
neutral master, keeps the head down to the neck and rounds the chin the neck
cut leaves flat. The head is solid ink; the eye patches and nose are holes in
it, the eyes are solid ink dots inside the patches, and a thin seam parts each
ear from the face. On a dark bar the bar's light colour fills the face and the
bar shows through the patches, which is how Dif looks; the earlier hollow head
with inked patches read as his negative there ([[BPR-1271]]). The coverage is
box-averaged into an 18 x 18 image and its 36 x 36 @2x partner, the @2x
lowered one pixel so its ink sits centred in the square AppKit centres.

It uses the standard library and ``scripts/dif_assets.py``'s PNG codec, never
an image tool, so ``check`` reproduces the committed bytes exactly on any
machine. Ordinary builds only consume the committed files; nothing here runs
in a build.

    python3 scripts/dif_status_item_template.py generate   # rewrite the pair
    python3 scripts/dif_status_item_template.py check      # compare and validate
"""

from __future__ import annotations

import argparse
import hashlib
import sys
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPOSITORY_ROOT / "scripts"))

import dif_assets  # noqa: E402  (the repository's own deterministic PNG codec)

SOURCE = REPOSITORY_ROOT / "src/adapters/qt/assets/dif/source/dif-neutral-master.png"
# The accepted d10 neutral master (src/adapters/qt/assets/dif/provenance.json).
# A different master is a different glyph: regenerate deliberately, not silently.
SOURCE_SHA256 = "15af5f8c072d039e98e16bdb8eeb121ce0eb74727fb3c9748217ce7ffbb4f34f"
OUTPUT_ROOT = REPOSITORY_ROOT / "src/adapters/qt/assets/status-item"
OUTPUTS = {18: "dif-template.png", 36: "dif-template@2x.png"}

# Recipe. Rows from the top of the master to the neck, the narrowest row
# between the head and the shoulders, so the arms do not join the head.
NECK_ROW = 566
OPAQUE_ALPHA = 128
# Fur darker than this (sRGB luma, 0-255) is a feature: the purple ears and
# eye patches, the eyes, nose and mouth. The pale face and body are not.
DARK_LUMA = 115
# Inside an eye patch, fur darker than this is the eye itself; its glint and
# the purple around it are not.
EYE_LUMA = 40
# The square the head is centred in, in source pixels: 38 output pixels per
# source run at 18 and 19 at 36, so both sizes sample whole source pixels.
CANVAS_SIDE = 684
# One point at 18 x 18, in source pixels.
POINT_SOURCE_PIXELS = CANVAS_SIDE // 18
# The seam between each ear and the face, in thirds of a source pixel: three
# quarters of a point.
EAR_SEAM_THIRDS = 3 * POINT_SOURCE_PIXELS * 3 // 4
# The chin. Below CHIN_TOP the head is clipped to the lower half of a
# superellipse |dx / CHIN_HALF_WIDTH|^3 + (dy / CHIN_DEPTH)^3 <= 1 centred on
# the canvas column, in canvas pixels.
CHIN_TOP = 420
CHIN_HALF_WIDTH = 300
CHIN_DEPTH = 150
# Whole output pixels each size's glyph is lowered at render time. The canvas
# head sits 106 source pixels from the top and 114 from the bottom, so at 36
# the faint ear tips start in row 5 and the chin ends six rows from the bottom:
# one pixel high in a status item AppKit centres. Lowering the @2x one pixel
# leaves 6 rows above and 5 below; the 18 is left alone, where a pixel is a
# whole point and lowering it would trade 2 above and 3 below for 3 and 2
# with a fainter top row ([[BPR-1271]]).
LOWERED_PIXELS = {18: 0, 36: 1}


class TemplateError(RuntimeError):
    """The source or a committed template differs from the recipe."""


def _luma(red: int, green: int, blue: int) -> int:
    return (2126 * red + 7152 * green + 722 * blue) // 10000


def _head_masks(image: dif_assets.RgbaImage) -> tuple[list[bytearray], list[bytearray], list[bytearray]]:
    """Silhouette, dark-fur and eye masks over the head, placed on the square canvas."""
    width = image.width
    pixels = image.pixels
    rows = [y for y in range(NECK_ROW) if any(pixels[(y * width + x) * 4 + 3] >= OPAQUE_ALPHA for x in range(width))]
    if not rows:
        raise TemplateError("the master has no opaque head rows")
    top = rows[0]
    columns = [
        x
        for x in range(width)
        if any(pixels[(y * width + x) * 4 + 3] >= OPAQUE_ALPHA for y in range(top, NECK_ROW))
    ]
    left, right = columns[0], columns[-1] + 1
    head_width, head_height = right - left, NECK_ROW - top
    if head_width > CANVAS_SIDE or head_height > CANVAS_SIDE:
        raise TemplateError("the head does not fit the template canvas")
    offset_x = left - (CANVAS_SIDE - head_width) // 2
    # Centred, then raised so the neck cut falls on a pixel boundary at both
    # sizes; otherwise the flat chin smears across two half-covered rows.
    neck_on_canvas = (CANVAS_SIDE + head_height) // 2
    neck_on_canvas -= neck_on_canvas % POINT_SOURCE_PIXELS
    offset_y = NECK_ROW - neck_on_canvas
    body = [bytearray(CANVAS_SIDE) for _ in range(CANVAS_SIDE)]
    dark = [bytearray(CANVAS_SIDE) for _ in range(CANVAS_SIDE)]
    eye = [bytearray(CANVAS_SIDE) for _ in range(CANVAS_SIDE)]
    for cy in range(CANVAS_SIDE):
        y = cy + offset_y
        if y < top or y >= NECK_ROW:
            continue
        for cx in range(CANVAS_SIDE):
            x = cx + offset_x
            if x < 0 or x >= width:
                continue
            index = (y * width + x) * 4
            if pixels[index + 3] < OPAQUE_ALPHA:
                continue
            body[cy][cx] = 1
            luma = _luma(pixels[index], pixels[index + 1], pixels[index + 2])
            if luma < DARK_LUMA:
                dark[cy][cx] = 1
            if luma < EYE_LUMA:
                eye[cy][cx] = 1
    return body, dark, eye


def _edge_distance(body: list[bytearray]) -> list[list[int]]:
    """Chamfer (3-4) distance from each pixel of a mask to the nearest pixel outside it, in thirds of a pixel."""
    side = len(body)
    far = 3 * side * 4
    distance = [[far if body[y][x] else 0 for x in range(side)] for y in range(side)]
    for y in range(side):
        row = distance[y]
        above = distance[y - 1] if y > 0 else None
        for x in range(side):
            if not row[x]:
                continue
            best = row[x]
            left = row[x - 1] + 3 if x > 0 else 3
            best = min(best, left)
            if above is not None:
                best = min(best, above[x] + 3)
                best = min(best, (above[x - 1] if x > 0 else 0) + 4)
                best = min(best, (above[x + 1] if x + 1 < side else 0) + 4)
            else:
                best = min(best, 3)
            if x == 0 or x + 1 == side:
                best = min(best, 3)
            row[x] = best
    for y in range(side - 1, -1, -1):
        row = distance[y]
        below = distance[y + 1] if y + 1 < side else None
        for x in range(side - 1, -1, -1):
            if not row[x]:
                continue
            best = row[x]
            best = min(best, (row[x + 1] if x + 1 < side else 0) + 3)
            if below is not None:
                best = min(best, below[x] + 3)
                best = min(best, (below[x + 1] if x + 1 < side else 0) + 4)
                best = min(best, (below[x - 1] if x > 0 else 0) + 4)
            else:
                best = min(best, 3)
            row[x] = best
    return distance


def _components(mask: list[bytearray]) -> list[list[tuple[int, int]]]:
    """The mask's 4-connected components, largest first, ties in scan order."""
    side = len(mask)
    seen = [bytearray(side) for _ in range(side)]
    found: list[list[tuple[int, int]]] = []
    for y in range(side):
        for x in range(side):
            if not mask[y][x] or seen[y][x]:
                continue
            seen[y][x] = 1
            stack = [(y, x)]
            component = []
            while stack:
                py, px = stack.pop()
                component.append((py, px))
                for ny, nx in ((py - 1, px), (py + 1, px), (py, px - 1), (py, px + 1)):
                    if 0 <= ny < side and 0 <= nx < side and mask[ny][nx] and not seen[ny][nx]:
                        seen[ny][nx] = 1
                        stack.append((ny, nx))
            found.append(component)
    return sorted(found, key=lambda component: -len(component))


def _mask_of(side: int, *components: list[tuple[int, int]]) -> list[bytearray]:
    mask = [bytearray(side) for _ in range(side)]
    for component in components:
        for y, x in component:
            mask[y][x] = 1
    return mask


def _features(dark: list[bytearray]) -> tuple[list[bytearray], list[bytearray], list[bytearray]]:
    """The ears, eye patches and nose: the five largest pieces of dark fur."""
    components = _components(dark)
    if len(components) < 5:
        raise TemplateError("the head has fewer than five dark features")
    largest = sorted(components[:4], key=lambda component: min(y for y, _ in component))
    ears, patches, nose = largest[:2], largest[2:], components[4]
    side = len(dark)
    nose_top = min(y for y, _ in nose)
    nose_middle = sum(x for _, x in nose) // len(nose)
    patch_top = min(min(y for y, _ in patch) for patch in patches)
    if not side // 3 <= nose_middle < side * 2 // 3 or nose_top <= patch_top:
        raise TemplateError("the fifth dark feature is not the nose")
    return _mask_of(side, *ears), _mask_of(side, *patches), _mask_of(side, nose)


def _inside_chin(x: int, y: int) -> bool:
    if y <= CHIN_TOP:
        return True
    dx = abs(x - CANVAS_SIDE // 2)
    dy = y - CHIN_TOP
    return dx**3 * CHIN_DEPTH**3 + dy**3 * CHIN_HALF_WIDTH**3 <= CHIN_HALF_WIDTH**3 * CHIN_DEPTH**3


def _ink(image: dif_assets.RgbaImage) -> list[bytearray]:
    """The glyph at canvas resolution: one where the template is ink."""
    body, dark, eye = _head_masks(image)
    ears, patches, nose = _features(dark)
    side = len(body)
    # Distance from each pixel outside the ears to the nearest ear pixel.
    not_ears = [bytearray(1 - value for value in row) for row in ears]
    to_ear = _edge_distance(not_ears)
    ink = [bytearray(side) for _ in range(side)]
    for y in range(side):
        body_row, ear_row, patch_row, nose_row, eye_row = body[y], ears[y], patches[y], nose[y], eye[y]
        ear_distance = to_ear[y]
        for x in range(side):
            if not body_row[x] or not _inside_chin(x, y):
                continue
            if patch_row[x]:
                ink[y][x] = eye_row[x]
            elif nose_row[x]:
                continue
            elif ear_row[x] or ear_distance[x] > EAR_SEAM_THIRDS:
                ink[y][x] = 1
    return ink


def render(size: int, source: dif_assets.RgbaImage | None = None, ink: list[bytearray] | None = None) -> bytes:
    """The committed PNG bytes for one size."""
    if CANVAS_SIDE % size:
        raise TemplateError(f"{size} does not divide the template canvas")
    if ink is None:
        ink = _ink(source if source is not None else _load_source())
    run = CANVAS_SIDE // size
    area = run * run
    lowered = LOWERED_PIXELS.get(size, 0)
    if any(any(row) for row in ink[CANVAS_SIDE - lowered * run :]):
        raise TemplateError(f"lowering the {size} glyph {lowered} pixels would cut its chin")
    out = bytearray()
    for oy in range(size):
        source_row = oy - lowered
        rows = ink[source_row * run : (source_row + 1) * run] if source_row >= 0 else []
        for ox in range(size):
            covered = sum(sum(row[ox * run : (ox + 1) * run]) for row in rows)
            out += bytes((0, 0, 0, (255 * covered + area // 2) // area))
    return dif_assets.encode_png(dif_assets.RgbaImage(size, size, bytes(out)))


def _load_source() -> dif_assets.RgbaImage:
    data = SOURCE.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != SOURCE_SHA256:
        raise TemplateError(f"the neutral master is not the accepted one ({digest})")
    return dif_assets.decode_png_bytes(data, "neutral master")


def validate(size: int, data: bytes) -> None:
    """A committed template is a black-on-alpha image of its size with a visible glyph."""
    image = dif_assets.decode_png_bytes(data, f"status item template {size}")
    if (image.width, image.height) != (size, size):
        raise TemplateError(f"the {size} template is {image.width} x {image.height}")
    pixels = image.pixels
    covered = 0
    opaque = 0
    for index in range(0, len(pixels), 4):
        red, green, blue, alpha = pixels[index : index + 4]
        if (red, green, blue) != (0, 0, 0):
            raise TemplateError(f"the {size} template has colour at pixel {index // 4}: a template image is black with alpha")
        covered += alpha > 0
        opaque += alpha >= 192
    total = size * size
    if not total // 5 <= covered <= total * 9 // 10 or opaque < total // 10:
        raise TemplateError(f"the {size} template's glyph covers {covered} of {total} pixels, {opaque} of them solid")


def check() -> None:
    ink = _ink(_load_source())
    for size, name in OUTPUTS.items():
        committed = (OUTPUT_ROOT / name).read_bytes()
        validate(size, committed)
        if committed != render(size, ink=ink):
            raise TemplateError(f"{name} is not what the recipe makes; run generate")


def generate() -> None:
    ink = _ink(_load_source())
    OUTPUT_ROOT.mkdir(parents=True, exist_ok=True)
    for size, name in OUTPUTS.items():
        data = render(size, ink=ink)
        validate(size, data)
        (OUTPUT_ROOT / name).write_bytes(data)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("command", choices=("generate", "check"))
    arguments = parser.parse_args(argv)
    try:
        generate() if arguments.command == "generate" else check()
    except (TemplateError, dif_assets.AssetError) as error:
        print(f"STATUS_ITEM_TEMPLATE_FAILED: {error}", file=sys.stderr)
        return 1
    print(f"STATUS_ITEM_TEMPLATE_OK: {arguments.command}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
