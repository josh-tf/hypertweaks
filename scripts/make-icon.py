"""The mod icon (Hypertweaks/Resources/Icon128.png), in our mods' style, flat white on transparent: Hyperbelt's and
Hyperpipes' gauge, needle at max, over two sliders where they have a belt and a pipe.
    uv run --no-project --with pillow python scripts/make-icon.py"""
import math
from pathlib import Path

from PIL import Image, ImageDraw

SIZE, S = 128, 1024
im = Image.new("L", (S, S))
d = ImageDraw.Draw(im)
P = lambda x, y: (x * S, y * S)
cx, cy = .5, .50
at = lambda r, a: P(cx + r * math.cos(math.radians(a)), cy - r * math.sin(math.radians(a)))


def arc(r0, r1, a0, a1, n=48):
    angles = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    d.polygon([at(r1, a) for a in angles] + [at(r0, a) for a in reversed(angles)], fill=255)


arc(.33, .40, 180, 48)                                                             # dial
arc(.29, .44, 40, 0)                                                               # its top zone
for a in (180, 147, 114, 81):
    arc(.25, .31, a - 2.2, a + 2.2, 4)                                             # ticks
d.polygon([at(.035, 104), at(.31, 14), at(.035, -76), at(.056, 194)], fill=255)    # needle at max
d.ellipse([*P(cx - .06, cy - .06), *P(cx + .06, cy + .06)], fill=255)              # hub
for y, x in ((.69, .68), (.87, .32)):                                              # sliders: a track, a gap, a knob
    d.rectangle([*P(.06, y - .035), *P(.94, y + .035)], fill=255)
    d.rectangle([*P(x - .10, y - .09), *P(x + .10, y + .09)], fill=0)
    d.rectangle([*P(x - .065, y - .08), *P(x + .065, y + .08)], fill=255)
out = Image.new("RGBA", (S, S), (255, 255, 255, 0))
out.putalpha(im)
out.resize((SIZE, SIZE), Image.LANCZOS).save(Path(__file__).resolve().parent.parent / "Hypertweaks/Resources/Icon128.png")
