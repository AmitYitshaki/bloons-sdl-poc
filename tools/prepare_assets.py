#!/usr/bin/env python3
"""
prepare_assets.py — converts the AI-generated images in assets_raw/ into the
final game assets in res/ (real RGBA PNGs, exact sizes, exact sprite-sheet grids).

Not part of the submission. Re-run it whenever an image in assets_raw/ changes:

    python tools/prepare_assets.py assets_raw res tools/preview.png

Requires: Python 3, Pillow, numpy, scipy.

Pipeline per asset:
  1. Background removal
       alpha   - image already has real transparency
       white   - flood-fill the white background from the image border (stops at the
                 dark outline), then color-to-alpha on a thin edge band to remove the
                 white anti-aliasing halo
       soft    - like white, but every light pixel connected to the border is
                 converted with color-to-alpha (soft smoke edges keep partial alpha)
       checker - the AI painted a fake grey/white checkerboard: flood-fill any light,
                 unsaturated pixel connected to the border
       none    - opaque image (map)
  2. Sprite sheets are split into N equal cells. One union bounding box is computed
     over all frames, so every frame is cropped with the same box and the animation
     keeps its registration (the body does not jump between frames).
  3. Uniform scale to fit the target cell (aspect ratio preserved), centered.
  4. Saved as RGBA PNG; sheets are re-assembled into an exact 1-row grid.
"""
import sys
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

# name: (background mode, frame count, target frame (w, h) or None = derive)
ASSETS = {
    "map.png":                ("none",    1, (1280, 720)),
    "panel.png":              ("checker", 1, (240, 240)),   # light grey fake background
    "button_start_sheet.png": ("white",   2, (None, 64)),   # width from aspect ratio
    "bloon.png":              ("checker", 1, (64, 64)),
    "monkey_sheet.png":       ("white",   4, (96, 96)),
    "cannon_sheet.png":       ("white",   4, (96, 96)),
    "dart.png":               ("white",   1, (16, 48)),
    "bomb.png":               ("white",   1, (32, 32)),
    "explosion_sheet.png":    ("soft",    6, (128, 128)),
    "cursor_sheet.png":       ("alpha",   2, (48, 48)),
    "icon_coin.png":          ("white",   1, (32, 32)),
    "icon_heart.png":         ("alpha",   1, (32, 32)),
    # pop_sheet.png is generated procedurally (white burst on white background
    # cannot be separated from the background) — see make_pop_sheet()
}


# ---------- background removal ----------

def border_connected(mask):
    """Keep only the True regions of mask that touch the image border."""
    labels, _ = ndimage.label(mask)
    edge = np.unique(np.concatenate([labels[0], labels[-1], labels[:, 0], labels[:, -1]]))
    edge = edge[edge != 0]
    return np.isin(labels, edge)


def color_to_alpha_white(rgb):
    """GIMP-style color-to-alpha against white. rgb: float array 0..255, shape (h, w, 3)."""
    a = (255.0 - rgb.min(axis=2)) / 255.0           # darkest channel decides opacity
    a = np.clip(a, 0.0, 1.0)
    safe = np.maximum(a, 1e-6)[..., None]
    col = (rgb - 255.0 * (1.0 - a[..., None])) / safe
    return np.clip(col, 0, 255), a


def remove_background(img, mode):
    img = img.convert("RGBA")
    if mode in ("alpha", "none"):
        return img
    arr = np.asarray(img).astype(np.float32)
    rgb = arr[..., :3]
    lo, hi = rgb.min(axis=2), rgb.max(axis=2)
    sat = hi - lo

    if mode == "white":
        bg = border_connected((lo > 232) & (sat < 22))
    elif mode == "soft":
        bg = border_connected((lo > 200) & (sat < 40))
    elif mode == "checker":
        bg = border_connected((lo > 150) & (sat < 18))
    else:
        raise ValueError(mode)

    alpha = np.full(lo.shape, 255.0)
    out_rgb = rgb.copy()

    if mode == "soft":
        col, a = color_to_alpha_white(rgb)
        out_rgb[bg] = col[bg]
        alpha[bg] = a[bg] * 255.0
    else:
        alpha[bg] = 0.0
        if mode == "white":
            # halo band: up to 3 px from the removed background
            band = ndimage.binary_dilation(bg, iterations=3) & ~bg
            col, a = color_to_alpha_white(rgb)
            out_rgb[band] = col[band]
            alpha[band] = np.minimum(alpha[band], a[band] * 255.0)

    out = np.dstack([out_rgb, alpha]).clip(0, 255).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


# ---------- framing ----------

def alpha_bbox(img, thresh=8):
    a = np.asarray(img)[..., 3]
    ys, xs = np.where(a > thresh)
    if len(xs) == 0:
        return None
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


def union(boxes):
    boxes = [b for b in boxes if b]
    return (min(b[0] for b in boxes), min(b[1] for b in boxes),
            max(b[2] for b in boxes), max(b[3] for b in boxes))


def fit_into(img, w, h):
    """Uniform scale to fit (w, h), centered on a transparent canvas."""
    s = min(w / img.width, h / img.height)
    nw, nh = max(1, round(img.width * s)), max(1, round(img.height * s))
    small = img.resize((nw, nh), Image.LANCZOS)
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    canvas.alpha_composite(small, ((w - nw) // 2, (h - nh) // 2))
    return canvas


def process(path, mode, frames, target):
    img = Image.open(path)
    if mode == "none":
        return img.convert("RGB").resize(target, Image.LANCZOS), target

    img = remove_background(img, mode)
    cw = img.width // frames
    cells = [img.crop((i * cw, 0, (i + 1) * cw, img.height)) for i in range(frames)]
    box = union([alpha_bbox(c) for c in cells])
    pad = 2
    box = (max(0, box[0] - pad), max(0, box[1] - pad),
           min(cw, box[2] + pad), min(img.height, box[3] + pad))
    crops = [c.crop(box) for c in cells]

    tw, th = target
    if tw is None:                                   # derive width from aspect ratio
        tw = round(th * crops[0].width / crops[0].height)

    sheet = Image.new("RGBA", (tw * frames, th), (0, 0, 0, 0))
    for i, c in enumerate(crops):
        sheet.alpha_composite(fit_into(c, tw, th), (i * tw, 0))
    return sheet, (tw, th)


# ---------- procedural pop animation ----------

def make_pop_sheet(frames=6, size=96, ss=4):
    """White cartoon burst with dark outline and flying shards, growing then fading."""
    S = size * ss
    sheet = Image.new("RGBA", (size * frames, size), (0, 0, 0, 0))
    rng = np.random.default_rng(7)
    shard_dirs = rng.uniform(0, 2 * np.pi, 10)
    shard_spd = rng.uniform(0.7, 1.0, 10)
    burst_scale = [0.35, 0.75, 1.0, 0.8, 0.45, 0.0]
    fade = [1.0, 1.0, 1.0, 0.85, 0.6, 0.3]
    for f in range(frames):
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        c = S / 2
        r_out = burst_scale[f] * S * 0.36
        if r_out > 0:
            pts = []
            for k in range(20):
                ang = k * np.pi / 10 + 0.15
                r = r_out if k % 2 == 0 else r_out * 0.55
                pts.append((c + r * np.cos(ang), c + r * np.sin(ang)))
            d.polygon(pts, fill=(255, 255, 255, 255), outline=(40, 40, 50, 255), width=3 * ss)
        dist = (0.15 + 0.17 * f) * S
        shard = 0.09 * S * (1.0 - 0.12 * f)
        for ang, spd in zip(shard_dirs, shard_spd):
            px, py = c + dist * spd * np.cos(ang), c + dist * spd * np.sin(ang)
            tri = [(px + shard * np.cos(ang), py + shard * np.sin(ang)),
                   (px + shard * 0.5 * np.cos(ang + 2.2), py + shard * 0.5 * np.sin(ang + 2.2)),
                   (px + shard * 0.5 * np.cos(ang - 2.2), py + shard * 0.5 * np.sin(ang - 2.2))]
            d.polygon(tri, fill=(255, 255, 255, 255), outline=(40, 40, 50, 255), width=1 * ss)
        im = im.resize((size, size), Image.LANCZOS)
        a = np.asarray(im).astype(np.float32)
        a[..., 3] *= fade[f]
        sheet.alpha_composite(Image.fromarray(a.astype(np.uint8), "RGBA"), (f * size, 0))
    return sheet


# ---------- report / preview ----------

def checker(w, h, s=8):
    yy, xx = np.mgrid[0:h, 0:w]
    m = ((xx // s + yy // s) % 2).astype(np.uint8)
    c = np.where(m[..., None] == 1, [255, 0, 255], [40, 200, 255]).astype(np.uint8)
    return Image.fromarray(c, "RGB").convert("RGBA")


def main(raw_dir, res_dir, preview_path):
    os.makedirs(res_dir, exist_ok=True)
    results = []
    for name, (mode, frames, target) in ASSETS.items():
        src = os.path.join(raw_dir, name)
        if not os.path.exists(src):
            print(f"MISSING  {name}")
            continue
        out, cell = process(src, mode, frames, target)
        out.save(os.path.join(res_dir, name), "PNG", optimize=True)
        results.append((name, out, frames, cell))

    pop = make_pop_sheet()
    pop.save(os.path.join(res_dir, "pop_sheet.png"), "PNG", optimize=True)
    results.append(("pop_sheet.png", pop, 6, (96, 96)))

    print(f"{'file':26} {'size':>10} {'frames':>6} {'frame':>9}  corner-alpha")
    for name, im, frames, cell in results:
        a = im.getpixel((0, 0))[3] if im.mode == "RGBA" else 255
        print(f"{name:26} {im.width:>4}x{im.height:<5} {frames:>6} {cell[0]:>4}x{cell[1]:<4}  {a}")

    # preview: every asset (except the map) on a loud checkerboard, scaled x2
    items = [(n, im) for n, im, _, _ in results if n != "map.png"]
    W = max(im.width * 2 for _, im in items) + 20
    H = sum(im.height * 2 + 30 for _, im in items) + 10
    prev = Image.new("RGBA", (W, H), (60, 60, 60, 255))
    d = ImageDraw.Draw(prev)
    y = 10
    for n, im in items:
        big = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        bg = checker(big.width, big.height)
        bg.alpha_composite(big)
        d.text((10, y), n, fill=(255, 255, 255, 255))
        prev.alpha_composite(bg, (10, y + 16))
        y += big.height + 30
    prev.convert("RGB").save(preview_path)


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    main(*sys.argv[1:])
