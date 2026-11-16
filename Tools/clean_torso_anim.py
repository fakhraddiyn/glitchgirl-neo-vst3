#!/usr/bin/env python3
"""
Cleans an AI-generated torso animation into a usable filmstrip.

These tools animate the whole frame: the breathing is real, but it rides on a
global zoom that drags her arms, the armour and the background with it. Two
passes fix that.

  1. stabilise - fit a similarity transform per frame against frame 1 and
     invert it, so only local deformation survives
  2. mask      - composite the result through the bodysuit's own alpha (holes
     filled, edges feathered) over the untouched original, so anything rigid
     comes from the source art and never from the generator

usage: clean_torso_anim.py <in.gif> <out.png> [--mirror-right]
       --mirror-right  rebuild a stiff right side from the livelier left
"""
import sys
import numpy as np
import cv2
from PIL import Image
from scipy import ndimage

DETAIL_SIGMA = 1.6      # scale of the detail layer transferred from the source

X, Y, W, H = 148, 144, 168, 260          # torso region in panel space
SUIT_IN_CROP = (155 - X, 151 - Y)        # bodysuit origin within the crop
REST = '/home/claude/glitchgirl/artist_kit/torso_clothed_1x.png'
SUIT = '/home/claude/glitchgirl/Resources/suit.png'


def load_frames(path):
    im = Image.open(path)
    out = []
    try:
        i = 0
        while True:
            im.seek(i)
            out.append(np.asarray(im.convert('RGB')).astype(np.float32))
            i += 1
    except EOFError:
        pass
    return out


def build_mask():
    """The torso only. Defined as an explicit per-row width profile rather than
    by segmentation: the garment's keyhole and highlights fragment any colour
    mask, and the bodysuit asset is a solid rectangle so its alpha is no help.
    Everything outside this is rigid and is taken from the source art."""
    # (row, centre_x, half_width) down the torso - collar, shoulders, bust,
    # waist, hips. Measured off the rest pose.
    # Starts below the silver collar ring and the GLITCH LEVELS plate, both of
    # which sit in the top ~22 rows and must never move.
    profile = [(0, 86, 0), (22, 85, 0), (34, 84, 32), (58, 83, 44),
               (85, 84, 50), (120, 84, 53), (155, 85, 50), (195, 86, 46),
               (228, 88, 41), (250, 90, 33), (259, 90, 22)]
    ys = np.array([p[0] for p in profile], float)
    cx = np.interp(np.arange(H), ys, [p[1] for p in profile])
    hw = np.interp(np.arange(H), ys, [p[2] for p in profile])

    xs = np.arange(W)[None, :]
    d = np.abs(xs - cx[:, None]) / hw[:, None]
    m = np.clip(1.0 - (d - 0.72) / 0.28, 0, 1)          # soft sides

    # fade out at the very top and bottom so no hard horizontal seam appears
    v = np.arange(H)[:, None]
    m *= np.clip((v - 22.0) / 14.0, 0, 1)      # nothing above the collar moves
    m *= np.clip((H - 1 - v) / 12.0, 0, 1)

    m = ndimage.gaussian_filter(m.astype(np.float32), 2.0)
    return np.clip(m, 0, 1)[..., None]


def stabilise(g0, gi):
    """Remove the global zoom/pan the generator applied."""
    orb = cv2.ORB_create(3000)
    bf = cv2.BFMatcher(cv2.NORM_HAMMING, crossCheck=True)
    k0, d0 = orb.detectAndCompute(g0, None)
    ki, di = orb.detectAndCompute(gi, None)
    if d0 is None or di is None:
        return None
    m = sorted(bf.match(d0, di), key=lambda x: x.distance)[:300]
    if len(m) < 12:
        return None
    src = np.float32([k0[x.queryIdx].pt for x in m]).reshape(-1, 1, 2)
    dst = np.float32([ki[x.trainIdx].pt for x in m]).reshape(-1, 1, 2)
    M, _ = cv2.estimateAffinePartial2D(src, dst, method=cv2.RANSAC,
                                       ransacReprojThreshold=2.5)
    return M


def main():
    src_path, out_path = sys.argv[1], sys.argv[2]
    mirror = '--mirror-right' in sys.argv

    frames = load_frames(src_path)
    rest = np.asarray(Image.open(REST).convert('RGB')).astype(np.float32)
    mask = build_mask()
    print(f"{len(frames)} frames, mask covers {float(mask.mean())*100:.1f}% of the crop")

    g0 = cv2.cvtColor(frames[0].astype(np.uint8), cv2.COLOR_RGB2GRAY)
    ref_lo = cv2.GaussianBlur(rest, (0, 0), DETAIL_SIGMA)
    ref_hi = rest - ref_lo                      # the source's crisp detail

    cleaned = []
    drifts = []
    gx, gy = np.meshgrid(np.arange(W), np.arange(H))

    for i, f in enumerate(frames):
        gi = cv2.cvtColor(f.astype(np.uint8), cv2.COLOR_RGB2GRAY)
        M = stabilise(g0, gi) if i else None

        if M is not None:
            s_ = float(np.sqrt(M[0, 0] ** 2 + M[0, 1] ** 2))
            drifts.append((s_, M[0, 2], M[1, 2]))
            warped = cv2.warpAffine(f, cv2.invertAffineTransform(M), (W, H),
                                    flags=cv2.INTER_LINEAR,
                                    borderMode=cv2.BORDER_REPLICATE)
        else:
            warped = f.copy()

        # only the torso may differ from the source art
        comp = rest * (1.0 - mask) + warped * mask

        # --- restore the detail the generator smoothed away -----------------
        # The source's detail layer is warped along the frame's own motion and
        # re-imposed. Outside the torso the flow is meaningless (those pixels
        # were frozen), so the detail is taken unwarped there - otherwise the
        # flow smears the rigid artwork.
        gc = cv2.cvtColor(np.clip(comp, 0, 255).astype(np.uint8), cv2.COLOR_RGB2GRAY)
        flow = cv2.calcOpticalFlowFarneback(g0, gc, None, 0.5, 4, 21, 3, 7, 1.5, 0)
        flow *= mask                                   # no motion outside the torso
        mx = (gx + flow[..., 0]).astype(np.float32)
        my = (gy + flow[..., 1]).astype(np.float32)
        hi_w = cv2.remap(ref_hi, mx, my, cv2.INTER_LINEAR,
                         borderMode=cv2.BORDER_REFLECT)
        hi = ref_hi * (1.0 - mask) + hi_w * mask
        comp = cv2.GaussianBlur(comp, (0, 0), DETAIL_SIGMA) + hi

        if mirror:
            half = W // 2
            flipped = comp[:, ::-1]
            ramp = np.clip((np.arange(W) - half) / (W * 0.22), 0, 1)[None, :, None]
            comp = comp * (1 - ramp * 0.55) + flipped * (ramp * 0.55)

        cleaned.append(np.clip(comp, 0, 255))

    if drifts:
        sc = [d[0] for d in drifts]
        print(f"removed global zoom spanning {min(sc):.3f} - {max(sc):.3f}x")

    strip = Image.new('RGB', (W, H * len(cleaned)))
    for i, c in enumerate(cleaned):
        strip.paste(Image.fromarray(c.astype(np.uint8), 'RGB'), (0, i * H))
    strip.convert('RGBA').save(out_path)
    print(f"wrote {out_path}  {W}x{H*len(cleaned)}  ({len(cleaned)} frames)")


if __name__ == '__main__':
    main()
