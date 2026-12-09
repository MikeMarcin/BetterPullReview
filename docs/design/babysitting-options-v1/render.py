#!/usr/bin/env python3
"""Renders html/*.html to png/ with headless Chrome, never the desktop.

Chrome runs headless on a throwaway profile directory of its own, so no browser
profile of the person at this Mac is read. A frame is drawn at 2x and cropped
to its stage; a fit frame is one 1920 x 1080 display at its own scaling.
Needs Google Chrome and Pillow.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"


def is_key(pixel):
    """The page's key colour (magenta), which no frame uses."""
    return pixel[0] > 200 and pixel[1] < 70 and pixel[2] > 200


def shoot(profile, source, target, width, height, scale):
    subprocess.run(
        [CHROME, "--headless=new", f"--user-data-dir={profile}", "--no-first-run", "--no-default-browser-check", "--disable-gpu", "--disable-extensions",
         "--hide-scrollbars", f"--force-device-scale-factor={scale}", f"--window-size={width},{height}", f"--screenshot={target}", source.as_uri()],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)


def crop_to_stage(path):
    image = Image.open(path).convert("RGB")
    width, height = image.size
    pixels = image.load()
    right = next(x for x in range(width - 1, -1, -1) if not is_key(pixels[x, 0]))
    bottom = next(y for y in range(height - 1, -1, -1) if not is_key(pixels[0, y]))
    image.crop((0, 0, right + 1, bottom + 1)).save(path, optimize=True)
    return (right + 1, bottom + 1)


def main():
    if not Path(CHROME).is_file():
        sys.exit(f"Google Chrome is not at {CHROME}")
    (HERE / "png").mkdir(exist_ok=True)
    for stale in (HERE / "png").glob("*.png"):
        stale.unlink()
    with tempfile.TemporaryDirectory(prefix="babysitting-options-chrome-") as profile:
        for source in sorted((HERE / "html").glob("*.html")):
            target = HERE / "png" / f"{source.stem}.png"
            fit = re.fullmatch(r"[a-z]-fit-(\d+)", source.stem)
            if fit:
                percent = int(fit.group(1))
                shoot(profile, source, target, round(1920 * 100 / percent), round(1080 * 100 / percent), percent / 100)
                image = Image.open(target).convert("RGB")
                image.save(target, optimize=True)
                size = image.size
            else:
                shoot(profile, source, target, 1400, 1100, 2)
                size = crop_to_stage(target)
            print(f"{target.name} {size[0]}x{size[1]}")


if __name__ == "__main__":
    main()
