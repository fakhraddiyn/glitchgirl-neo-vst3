#!/usr/bin/env python3
"""
Generates a torso breathing filmstrip from the panel artwork.

Warping alone failed because it moves pixels but not the light sitting on
them. This does the opposite emphasis: tiny geometry, and the shading is
re-synthesised per frame - highlights strengthen and travel as the chest
rises, the shadow under the bust deepens, the belly follows a beat later.

usage: make_torso_strip.py <out.png> [frames]
"""
import sys
import numpy as np
from PIL import Image, ImageFilter

X, Y, W, H = 148, 144, 168, 260
BASE = '/home/claude/glitchgirl/Resources/base.png'
SUIT = '/home/claude/glitchgirl/Resources/suit.png'

# vertical bands, normalised 0 = collar, 1 = hips
CHEST_C, CHEST_W = 0.30, 0.22     # upper chest / ribcage
BUST_C,  BUST_W  = 0.47, 0.16
BELLY_C, BELLY_W = 0.70, 0.20


def gauss(v, c, w):
    return np.exp(-(((v - c) / w) ** 2))


def breath_curve(p):
    """Quick inhale, this strip only covers rest -> peak (player ping-pongs)."""
    return float(np.sin(p * np.pi * 0.5))


def build_rest():
    base = Image.open(BASE).convert('RGBA')
    suit = Image.open(SUIT).convert('RGBA')
    full = base.copy()
    full.paste(suit, (155, 151), suit)
    return full.crop((X, Y, X + W, Y + H))


def main():
    out = sys.argv[1]
    frames = int(sys.argv[2]) if len(sys.argv) > 2 else 12

    rest = build_rest()
    rgb = np.asarray(rest.convert('RGB')).astype(np.float32) / 255.0
    alpha = np.asarray(rest)[:, :, 3:4].astype(np.float32) / 255.0

    yy = np.linspace(0, 1, H)[:, None]
    xx = np.linspace(0, 1, W)[None, :]

    # horizontal falloff so nothing at the frame edge ever changes
    hmask = np.clip(np.sin(np.pi * xx) ** 0.7, 0, 1)
    hmask = np.where(xx < 0.06, 0.0, hmask)
    hmask = np.where(xx > 0.94, 0.0, hmask)
    # and vertical: hips are pinned
    vmask = np.clip(1.0 - np.clip((yy - 0.80) / 0.20, 0, 1), 0, 1)

    lum = rgb.mean(axis=2)
    soft = np.asarray(Image.fromarray((lum * 255).astype(np.uint8))
                      .filter(ImageFilter.GaussianBlur(7))).astype(np.float32) / 255.0
    relief = lum - soft          # >0 highlights, <0 shadows

    strip = Image.new('RGBA', (W, H * frames))

    for i in range(frames):
        b = breath_curve(i / max(1, frames - 1))
        belly_b = breath_curve(max(0.0, i / max(1, frames - 1) - 0.14) / 0.86)

        chest = gauss(yy, CHEST_C, CHEST_W) * b
        bust  = gauss(yy, BUST_C,  BUST_W)  * b
        belly = gauss(yy, BELLY_C, BELLY_W) * belly_b
        drive = (chest + bust + belly) * hmask * vmask

        # --- 1. re-synthesised light -------------------------------------
        # the form becomes more pronounced: highlights lift, shadows deepen
        shade = relief * drive * 2.1
        # upper chest tilts toward the light as it rises
        tilt = (gauss(yy, CHEST_C, CHEST_W * 1.3) * b) * hmask * vmask * 0.055
        # and the shadow under the bust gathers
        gather = (gauss(yy, BUST_C + 0.09, 0.07) * b) * hmask * vmask * 0.07

        lit = rgb + shade[..., None] + tilt[..., None] - gather[..., None]

        # --- 2. a little geometry, far less than before -------------------
        lift = (1.5 * chest + 1.2 * bust + 0.8 * belly) * hmask * vmask
        rows = np.clip(np.arange(H)[:, None] + lift, 0, H - 1)
        r0 = np.floor(rows).astype(int)
        r1 = np.clip(r0 + 1, 0, H - 1)
        f = (rows - r0)[..., None]
        cols = np.arange(W)[None, :]
        warped = lit[r0, cols] * (1 - f) + lit[r1, cols] * f

        frame = np.clip(warped, 0, 1)
        img = np.concatenate([frame, alpha], axis=2)
        strip.paste(Image.fromarray((img * 255).astype(np.uint8), 'RGBA'), (0, i * H))

    strip.save(out)
    print(f"wrote {out}  {W}x{H*frames}  ({frames} frames)")


if __name__ == '__main__':
    main()
