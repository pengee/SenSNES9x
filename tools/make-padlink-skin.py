#!/usr/bin/env python3
"""Draws assets/padlink/snes.png and writes assets/padlink/snes.json from the same coordinates.

The skin the phone draws for a PadLink controller: a SNES pad in the colours of this app's screen
(see qml/main.qml - the stick and the buttons step back there when a pad drives, and the phone takes
their place with this). The picture and its zones come out of one script, so a zone can never sit
beside its button. Replace the picture with drawn art if you like - then the zones in the JSON have
to follow it by hand (tools/measure-skin.py of SensNES measures a colour mask).

  python tools/make-padlink-skin.py
"""
import json
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HERE, "assets", "padlink")

W, H = 1500, 700
BG, BODY, EDGE = "#0e0b0a", "#2a211e", "#4a3a32"
DARK, HUB, MARK = "#141110", "#1d1715", "#6b5346"
INK, GOLD = "#f2e6da", "#eab52c"

# every element once; the JSON gets the same rects
L = (110, 60, 320, 90)
R = (1070, 60, 320, 90)
DPAD = (132, 217, 316, 316)
SELECT, START = (640, 445, 170, 64), (860, 445, 170, 64)
D = 150
FACE = {                                          # label: (rect, colour of the keycap)
    "Y": ((1040, 200, D, D), "#0d9159"),
    "X": ((1230, 200, D, D), "#0f58c8"),
    "B": ((1040, 390, D, D), GOLD),
    "A": ((1230, 390, D, D), "#d5122a"),
}


def font(px):
    for path in ("C:/Windows/Fonts/DejaVuSans-Bold.ttf", "C:/Windows/Fonts/arialbd.ttf"):
        if os.path.isfile(path):
            return ImageFont.truetype(path, px)
    return ImageFont.load_default(px)


def cornered(box):                                                    # (x, y, w, h) -> two corners
    return [box[0], box[1], box[0] + box[2], box[1] + box[3]]


def centred(d, box, text, f, ink):
    w = d.textlength(text, font=f)
    bb = f.getbbox(text)
    d.text((box[0] + (box[2] - w) / 2, box[1] + (box[3] - bb[3]) / 2 - bb[1]), text, font=f, fill=ink)


def main():
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)

    d.rounded_rectangle([70, 110, 1430, 640], radius=120, fill=BODY, outline=EDGE, width=4)
    for box, label in ((L, "L"), (R, "R")):
        d.rounded_rectangle(cornered(box), radius=24, fill=EDGE)
        centred(d, box, label, font(44), INK)

    cx, cy = DPAD[0] + DPAD[2] / 2, DPAD[1] + DPAD[3] / 2          # the cross, arm over arm
    x, y, w, h = DPAD
    d.rounded_rectangle([cx - 62, y, cx + 62, y + h], radius=16, fill=DARK)
    d.rounded_rectangle([x, cy - 62, x + w, cy + 62], radius=16, fill=DARK)
    d.ellipse([cx - 52, cy - 52, cx + 52, cy + 52], fill=HUB)
    t = 26                                                          # four faint arrows on the arms
    for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        ax, ay = cx + dx * 118, cy + dy * 118
        d.polygon([(ax + dy * t * 0.7 - dx * t, ay + dx * t * 0.7 - dy * t),
                   (ax - dy * t * 0.7 - dx * t, ay - dx * t * 0.7 - dy * t),
                   (ax + dx * t * 1.3, ay + dy * t * 1.3)], fill=MARK)

    for box, label in ((SELECT, "SELECT"), (START, "START")):
        d.rounded_rectangle(cornered(box), radius=30, fill=EDGE)
        centred(d, box, label, font(34), INK)

    for label, (box, tint) in FACE.items():
        d.ellipse(cornered(box), fill=tint, outline="#141110", width=5)
        centred(d, box, label, font(64), "#2a211e" if tint == GOLD else "white")

    os.makedirs(OUT, exist_ok=True)
    im.quantize(colors=64).save(os.path.join(OUT, "snes.png"), optimize=True)

    zones = [
        {"kind": "dpad", "shape": "cross", "x": DPAD[0], "y": DPAD[1], "w": DPAD[2], "h": DPAD[3],
         "dead": 0.12, "up": 4, "down": 5, "left": 6, "right": 7},
        {"kind": "button", "id": 10, "label": "L", "x": L[0], "y": L[1], "w": L[2], "h": L[3]},
        {"kind": "button", "id": 11, "label": "R", "x": R[0], "y": R[1], "w": R[2], "h": R[3]},
        {"kind": "button", "id": 2, "label": "SELECT", "x": SELECT[0], "y": SELECT[1], "w": SELECT[2], "h": SELECT[3]},
        {"kind": "button", "id": 3, "label": "START", "x": START[0], "y": START[1], "w": START[2], "h": START[3]},
    ]
    for label, (box, _) in FACE.items():                           # libretro ids, as plat.h
        zones.append({"kind": "button", "id": {"B": 0, "Y": 1, "A": 8, "X": 9}[label], "label": label,
                      "shape": "circle", "x": box[0], "y": box[1], "w": box[2], "h": box[3]})
    body = ",\n".join("    " + json.dumps(z, separators=(", ", ": ")) for z in zones)
    with open(os.path.join(OUT, "snes.json"), "w", newline="\n") as f:
        f.write('{\n  "proto": 1,\n  "console": "snes",\n  "name": "SNES",\n  "zones": [\n' + body + "\n  ]\n}\n")
    print("assets/padlink/snes.png", os.path.getsize(os.path.join(OUT, "snes.png")) // 1024, "kB,",
          len(zones), "zones")


if __name__ == "__main__":
    main()
