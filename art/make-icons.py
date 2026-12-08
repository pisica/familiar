#!/usr/bin/env python3
"""Makes the app icon's sizes in src/ui/icons/ from the artwork in art/.

    python3 art/make-icons.py      (needs Pillow: apt install python3-pil)

Small sizes use the head alone (icon-head.png), which stays readable in a tray
or taskbar; large sizes use the whole dragon (icon-full.png). Each picture is
trimmed to its drawing and centred in a square with a small even margin, so
both fill their icon the same way whatever empty space the artwork has.

Run it after changing either picture, and commit the results.
"""
from pathlib import Path

from PIL import Image

ART = Path(__file__).resolve().parent
OUT = ART.parent / "src" / "ui" / "icons"
SMALL = [16, 22, 24, 32, 48]  # from icon-head.png
LARGE = [64, 128, 256, 512]  # from icon-full.png
MARGIN = 0.04  # of the icon's size, on each side
VISIBLE = 24  # alpha above which a pixel counts as part of the drawing


def squared(image: Image.Image) -> Image.Image:
    """The drawing alone, centred in a transparent square with MARGIN around it."""
    bbox = image.getchannel("A").point(lambda a: 255 if a > VISIBLE else 0).getbbox()
    drawing = image.crop(bbox)
    side = round(max(drawing.size) / (1 - 2 * MARGIN))
    square = Image.new("RGBA", (side, side))
    square.alpha_composite(
        drawing, ((side - drawing.width) // 2, (side - drawing.height) // 2))
    return square


OUT.mkdir(exist_ok=True)
for old in OUT.glob("familiar-*.png"):
    old.unlink()
for source, sizes in (("icon-head.png", SMALL), ("icon-full.png", LARGE)):
    image = squared(Image.open(ART / source).convert("RGBA"))
    for size in sizes:
        image.resize((size, size), Image.LANCZOS).save(
            OUT / f"familiar-{size}.png", optimize=True)
        print(f"familiar-{size}.png from {source}")
