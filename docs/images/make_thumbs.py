"""Cuts the small face pictures for README.md out of firmware/previews/screens.png.

Run from the repo's top folder after preview.py has drawn a new screens.png:
    python docs/images/make_thumbs.py
The numbers are row and column in screens.png. Check them if screens were added.
"""
from PIL import Image, ImageDraw

FACES = {
    "idle": (0, 0), "pondering": (0, 1), "working": (0, 2), "needs-you": (0, 3),
    "done": (0, 4), "error": (0, 5), "asleep": (0, 6), "tidying": (2, 0),
    "usage": (2, 3), "new-year": (3, 2), "weather": (3, 5), "sweating": (3, 6),
    "limit-low": (4, 0), "big-one": (5, 4), "helpers": (5, 5), "setup": (5, 6),
    "online": (6, 4),
}
sheet = Image.open("firmware/previews/screens.png").convert("RGB")
for name, (row, col) in FACES.items():
    x, y = 16 + 256 * col, 16 + 280 * row
    face = sheet.crop((x, y, x + 240, y + 240))
    mask = Image.new("L", (960, 960))
    ImageDraw.Draw(mask).ellipse((4, 4, 955, 955), fill=255)
    face.putalpha(mask.resize((240, 240), Image.LANCZOS))
    face.save(f"docs/images/screens/{name}.png", optimize=True)
