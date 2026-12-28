#!/usr/bin/env python3
"""The one test that stands in for the car's screen: mirrors the fragment shader of src/screen.c and asks, for every
pixel of the game rectangle, which texels the LINEAR filter taps. Every tap must land inside the fw x fh block that
glTexSubImage2D actually wrote; anything beyond reads the untouched part of the GAME_W x GAME_H allocation, and on the
unit's PowerVR that is white. This is exactly the bug the car found in letter AA (a first SNES frame showed whole but
squeezed into an upper-left box with white behind it) - Unicorn stubs GL, so nothing else here could ever see it.

  python tests/mapping.py
"""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fails = 0


def check(what, yes):
    global ok, fails
    if yes:
        ok += 1
    else:
        fails += 1
        print("FAIL:", what)


def shader(vx, vy, s, size, div):
    """src/screen.c: the vertex shader's v, then the fragment shader's arithmetic, then the texture coordinate.
    s is the scale per axis (screen pixels over picture texels), div what the last line divides by - the allocation
    when right, the picture when it was letter AA."""
    at = (min(max(vx * size[0], 0.5), size[0] - 0.5), min(max(vy * size[1], 0.5), size[1] - 0.5))
    out = []
    for a, k in zip(at, s):
        d = math.modf(a)[0] - 0.5
        r = max(0.5 - 0.5 / k, 0.0)                  # negative r (drawing smaller than native) is undefined in GLSL
        f = (d - max(-r, min(r, d))) * k + 0.5
        out.append(math.floor(a) + f)
    return out[0] / div[0], out[1] / div[1]


def taps(fw, fh, w, h, div, alloc):
    """Every sampled pixel of the game rectangle: does its LINEAR tap (texels floor and floor+1 of coord * the
    allocation) stay inside the written fw x fh block, and how near the centre of the outer texel does it get -
    short of the outer texels would mean the picture does not fill the quad."""
    s = (w / fw, h / fh)
    inside, reach = True, [-9e9, -9e9]
    xs = sorted({0, w - 1} | set(range(0, w, 5)))
    ys = sorted({0, h - 1} | set(range(0, h, 5)))
    for px in xs:
        for py in ys:
            vx = (px + 0.5) / w                     # vertex shader: v = p * 0.5 + 0.5 over p in [-1, 1], and the
            vy = 1.0 - (py + 0.5) / h               # viewport maps that to this pixel
            uv = shader(vx, vy, s, (fw, fh), div)
            for i, (c, n, lim) in enumerate(((uv[0], alloc[0], fw), (uv[1], alloc[1], fh))):
                lo, hi = c * n - 0.5, c * n + 0.5   # the tap mixes texels floor(lo) and floor(lo)+1, the second one
                if lo < -1e-6 or hi > lim + 1e-6:   # with weight 0 at lo exactly integral - a clean edge is fine
                    inside = False
                reach[i] = max(reach[i], hi)
    return inside, [lim - 0.5 - reach[i] for i, lim in enumerate((fw, fh))]


# what the shader in src/screen.c divides by, and that both numbers are plat.h's allocation and not the frame's size
source = open(os.path.join(HERE, "src", "screen.c")).read()
plat = open(os.path.join(HERE, "src", "plat.h")).read()
check("the shader divides by the allocation macros",
      '(floor(at) + f) / vec2(" SCREEN_GLSL(GAME_W) ", " SCREEN_GLSL(GAME_H) "))' in source)
check("no division by the picture size is left", "/ size)" not in source)
check("the shader clamps to the texel centres", "clamp(v * size, vec2(0.5), size - vec2(0.5))" in source)
check("the seam band cannot go negative", "max(0.5 - 0.5 / s, 0.0)" in source)

# the allocation the test then simulates, taken from plat.h (the C build spells it out via the same macros; a quick
# `zig cc -E src/screen.c` shows vec2(512.0, 478.0) in the string - mapping.py checks the source text instead)
gw, gh = re.search(r"#define GAME_W (\d+)", plat), re.search(r"#define GAME_H (\d+)", plat)
check("plat.h still defines the allocation", gw and gh)
GAME_W, GAME_H = int(gw.group(1)), int(gh.group(1))

for fw, fh in ((256, 224), (512, 448), (320, 224), (256, 239), (512, 224)):
    for w, h in ((748, 561), (374, 280)):               # the full game rectangle, and a future tile
        inside, span = taps(fw, fh, w, h, (GAME_W, GAME_H), (GAME_W, GAME_H))
        check("%dx%d on %dx%d: every tap inside the written block" % (fw, fh, w, h), inside)
        check("%dx%d on %dx%d: the picture still spans the quad" % (fw, fh, w, h), max(span) <= 1.0)

# and the shape of the old bug: divide by the picture as letter AA did and the outer half of the quad taps past the
# written block entirely; the picture ended where coord hits fw/GAME_W - the upper-left box of the photograph, a
# little under half the quad on each axis (256/512 by 224/478) for a 256x224 frame
bad = shader(1.0, 1.0, (748 / 256, 561 / 224), (256, 224), (256, 224))
check("this test would have caught letter AA", bad[0] * GAME_W > 256.0 + 1e-6 and bad[1] * GAME_H > 224.0 + 1e-6)
check("letter AA's box was about a quarter of the quad", 0.42 < 256.0 / GAME_W < 0.55 and 0.40 < 224.0 / GAME_H < 0.52)

print("%d ok, %d fail" % (ok, fails))
sys.exit(1 if fails else 0)
