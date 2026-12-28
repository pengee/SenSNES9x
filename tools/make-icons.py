#!/usr/bin/env python3
"""Makes the app's icons (needs Pillow) -> assets/*.png: a pad drawn here, in the app's colours, on a dark tile.
The tile leaves room around it: the unit scales the whole canvas, as its own packages expect."""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

W = 1024
big = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(big)
d.rounded_rectangle([112, 112, 912, 912], 120, fill="#120c0a", outline="#7a2414", width=14)

for cx in (330, 694):                                 # the shoulders, peeking over the top edge as on a real pad
    d.rounded_rectangle([cx - 92, 322, cx + 92, 420], 48, fill="#c9b3a3", outline="#7a2414", width=10)
body = 232, 372, 792, 706                             # the pad, fat and round like the one in the app's controls
d.rounded_rectangle(body, 150, fill="#f2e6da", outline="#c9b3a3", width=12)
d.rectangle([322, 452, 382, 626], fill="#2a211e")     # the stick, drawn as a cross of bars
d.rectangle([266, 496, 438, 582], fill="#2a211e")
for cx, cy in ((452, 545), (517, 545)):               # SELECT and START, two small pills in the middle
    d.rounded_rectangle([cx, 530, cx + 55, 562], 16, fill="#6b5346")
for cx, cy, cap in ((671, 471, "#0f58c8"), (603, 539, "#0d9159"), (739, 539, "#d5122a"), (671, 607, "#eab52c")):
    edge = "#%02x%02x%02x" % tuple(int(cap[1 + 2 * i:3 + 2 * i], 16) * 55 // 100 for i in range(3))
    d.ellipse([cx - 46, cy - 46, cx + 46, cy + 46], fill=cap, outline=edge, width=10)  # a diamond of X Y A B, in keycap colours

for name, size in (("app_pane", 84), ("icon", 84), ("mini", 80), ("tile_icon", 176)):
    big.resize((size, size), Image.LANCZOS).save(os.path.join(HERE, "assets", name + ".png"))
print("wrote assets/app_pane.png icon.png mini.png tile_icon.png")
