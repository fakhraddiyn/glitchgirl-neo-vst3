#!/usr/bin/env python3
"""
Turns an animation of the whole GlitchGirl panel into one of the plugin's body strips.

The animation tool softens and re-renders the entire frame, so only HER is
taken from it: the area that actually moves is cut out and laid over the
untouched original, and everything else (background, labels, knobs, frame)
stays pixel-exact from Resources/base.png.

  1. align   - register the animation to the original panel. Handles a video
               that is the panel scaled to cover a different aspect ratio
               (a 9:16 clip crops the sides), in which case only the visible
               part of the panel can be animated
  2. find    - union over time of where the picture changes = where she is
  3. cut     - fill, keep the largest blob, grow it, feather the edge. The
               title and copyright bands can be excluded: generators garble
               text, and those bands are never part of her
  4. loop    - optionally take one cycle and crossfade its tail so it closes
  5. pack    - crop to that area, one frame per cell of a grid, RGBA

usage:
  make_body_anim.py <clip.gif|clip.mp4> --skin clothed|bare
        [--start N] [--frames N] [--blend K] [--frame-ms MS] [--exclude-text]

writes Resources/body_anim[_bare].png and Source/GGBodyAnim[Bare].h
"""
import argparse
import glob
import os
import subprocess
import tempfile
import numpy as np
import cv2
from PIL import Image
from scipy import ndimage

ROOT = '/home/claude/glitchgirl'
PW, PH = 432, 532            # panel space
S = 2                        # work at 2x for a cleaner mask
SUIT_AT = (155, 151)         # bodysuit overlay origin in panel space
CHANGE_THRESHOLD = 22        # blurred 0..255 change that counts as "she moves"
COLS = 6
TEXT_TOP, TEXT_BOTTOM = 36, 500   # panel rows between the title and copyright bands


def load_frames(path):
    """Returns frames and the source's frame time in milliseconds."""
    if path.lower().endswith('.gif'):
        im = Image.open(path)
        out = []
        for i in range(im.n_frames):
            im.seek(i)
            out.append(np.asarray(im.convert('RGB')))
        return np.stack(out), float(im.info.get('duration', 70))
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-vsync', '0',
                        f'{d}/f%04d.png'], check=True)
        files = sorted(glob.glob(f'{d}/f*.png'))
        out = np.stack([np.asarray(Image.open(f).convert('RGB')) for f in files])
        probe = subprocess.run(
            ['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries',
             'stream=r_frame_rate', '-of', 'default=nw=1:nk=1', path],
            capture_output=True, text=True, check=True).stdout.strip()
        num, den = (probe.split('/') + ['1'])[:2]
        return out, 1000.0 * float(den) / float(num)


def panel_art(skin):
    base = Image.open(f'{ROOT}/Resources/base.png').convert('RGBA')
    if skin == 'clothed':
        base.alpha_composite(Image.open(f'{ROOT}/Resources/suit.png').convert('RGBA'), SUIT_AT)
    return base.convert('RGB')


def initial_map(h, w):
    """panel@S -> clip pixel map (inverse-map form) for a clip that is the
    panel scaled to cover its frame, centred."""
    sc = max(w / PW, h / PH)
    return np.array([[sc / S, 0, -(PW * sc - w) / 2],
                     [0, sc / S, -(PH * sc - h) / 2]], np.float32)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('clip')
    ap.add_argument('--skin', choices=['clothed', 'bare'], default='clothed')
    ap.add_argument('--start', type=int, default=0)
    ap.add_argument('--frames', type=int, default=0, help='length of the loop (0 = all)')
    ap.add_argument('--blend', type=int, default=0, help='frames of tail crossfade')
    ap.add_argument('--frame-ms', type=float, default=0, help='playback time per frame')
    ap.add_argument('--exclude-text', action='store_true')
    args = ap.parse_args()

    frames, src_ms = load_frames(args.clip)
    h, w = frames.shape[1:3]
    orig = np.asarray(panel_art(args.skin).resize((PW * S, PH * S), Image.LANCZOS))

    # 1. align
    M0 = initial_map(h, w)

    def to_panel(v, M, interp=cv2.INTER_LANCZOS4):
        return cv2.warpAffine(v, M, (PW * S, PH * S),
                              flags=interp | cv2.WARP_INVERSE_MAP,
                              borderMode=cv2.BORDER_CONSTANT, borderValue=0)

    valid = to_panel(np.full((h, w), 255, np.uint8), M0, cv2.INTER_LINEAR) > 250
    fit = valid.copy()
    if args.exclude_text:
        fit[:TEXT_TOP * S] = False
        fit[TEXT_BOTTOM * S:] = False
    fit = cv2.erode(fit.astype(np.uint8), np.ones((15, 15), np.uint8))
    a = cv2.GaussianBlur(cv2.cvtColor(orig, cv2.COLOR_RGB2GRAY), (0, 0), 2).astype(np.float32)
    b = cv2.GaussianBlur(cv2.cvtColor(to_panel(frames[0], M0), cv2.COLOR_RGB2GRAY),
                         (0, 0), 2).astype(np.float32)
    Wm = np.eye(2, 3, dtype=np.float32)
    cc, Wm = cv2.findTransformECC(
        a, b, Wm, cv2.MOTION_AFFINE,
        (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 300, 1e-7), fit, 5)
    print(f'alignment correlation {cc:.4f}')
    M = (np.vstack([M0, [0, 0, 1]]) @ np.vstack([Wm, [0, 0, 1]]))[:2].astype(np.float32)
    al = np.stack([to_panel(f, M) for f in frames])
    valid = to_panel(np.full((h, w), 255, np.uint8), M, cv2.INTER_LINEAR) > 250

    # 2. loop (before finding motion, so a one-off settle doesn't enlarge the cut)
    n_all = len(al)
    start = args.start
    length = args.frames or (n_all - start)
    seg = al[start:start + length].astype(np.float32)
    if args.blend and start >= args.blend:
        k = args.blend
        for j in range(k):
            t = (j + 1) / (k + 1)
            seg[length - k + j] = (1 - t) * seg[length - k + j] + t * al[start - k + j]
    al = seg.astype(np.uint8)
    n = len(al)

    # 3. where does it change?
    blur = np.stack([cv2.GaussianBlur(x.astype(np.float32), (0, 0), 3) for x in al])
    chg = np.abs(blur - blur[0]).mean(3).max(0)
    chg[~valid] = 0
    if args.exclude_text:
        chg[:TEXT_TOP * S] = 0
        chg[TEXT_BOTTOM * S:] = 0

    m = chg > CHANGE_THRESHOLD
    m = ndimage.binary_closing(m, structure=np.ones((3, 3)), iterations=7)
    m = ndimage.binary_fill_holes(m)
    lab, k = ndimage.label(m)
    sizes = ndimage.sum(m, lab, range(1, k + 1))
    m = lab == (1 + int(np.argmax(sizes)))
    m = ndimage.binary_opening(m, iterations=4)
    m = ndimage.binary_dilation(m, iterations=10)
    mask = ndimage.gaussian_filter(m.astype(np.float32), 6.0)

    # never reach the clip's own edge, and never into the text bands
    mask *= cv2.erode(valid.astype(np.uint8), np.ones((31, 31), np.uint8)).astype(np.float32)
    if args.exclude_text:
        v = np.arange(PH * S, dtype=np.float32)[:, None] / S
        mask *= np.clip((v - TEXT_TOP) / 6.0, 0, 1) * np.clip((TEXT_BOTTOM - v) / 6.0, 0, 1)

    # 4. pack at panel resolution
    a1 = np.stack([cv2.resize(x, (PW, PH), interpolation=cv2.INTER_AREA) for x in al])
    m1 = cv2.resize(mask, (PW, PH), interpolation=cv2.INTER_AREA)
    ys, xs = np.nonzero(m1 > 0.004)
    x0, x1 = max(0, xs.min() - 2), min(PW, xs.max() + 3)
    y0, y1 = max(0, ys.min() - 2), min(PH, ys.max() + 3)
    cw, ch = x1 - x0, y1 - y0
    rows = (n + COLS - 1) // COLS
    sheet = np.zeros((rows * ch, COLS * cw, 4), np.uint8)
    alpha = (np.clip(m1[y0:y1, x0:x1], 0, 1) * 255).astype(np.uint8)
    for i in range(n):
        r, c = divmod(i, COLS)
        sheet[r * ch:(r + 1) * ch, c * cw:(c + 1) * cw, :3] = a1[i, y0:y1, x0:x1]
        sheet[r * ch:(r + 1) * ch, c * cw:(c + 1) * cw, 3] = alpha
    img = Image.fromarray(sheet, 'RGBA').quantize(
        colors=256, method=Image.FASTOCTREE, dither=Image.Dither.NONE)

    suffix, ns = ('', 'GGBodyAnim') if args.skin == 'clothed' else ('_bare', 'GGBodyAnimBare')
    img.save(f'{ROOT}/Resources/body_anim{suffix}.png', optimize=True)
    ms = args.frame_ms or src_ms
    with open(f'{ROOT}/Source/{ns}.h', 'w') as f:
        f.write('// Generated by Tools/make_body_anim.py - do not edit by hand.\n'
                f'#pragma once\n\nnamespace {ns}\n{{\n'
                f'    inline constexpr int x = {x0}, y = {y0};      // panel space\n'
                f'    inline constexpr int w = {cw}, h = {ch};        // one frame\n'
                f'    inline constexpr int cols = {COLS};\n'
                f'    inline constexpr int frames = {n};\n'
                f'    inline constexpr double frameSeconds = {ms / 1000.0};\n'
                '}\n')
    print(f'{args.skin}: {n} frames, cell {cw}x{ch} at ({x0},{y0}), '
          f'sheet {sheet.shape[1]}x{sheet.shape[0]}, '
          f'mask covers {float(m1.mean()) * 100:.1f}% of the panel, '
          f'{os.path.getsize(f"{ROOT}/Resources/body_anim{suffix}.png") / 1e6:.1f} MB')
    np.save(f'/tmp/mask_{args.skin}.npy', m1)


if __name__ == '__main__':
    main()
