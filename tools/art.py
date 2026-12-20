"""Morphz artwork that is not part of the rendered panel, drawn from code (Pillow + NumPy).

What lies under and on the glass: the light table's field (four colours, one a source, running into each other the
way the sources do), the player's puck and the live light, the sixteen analyser bars, the pictures of the source
models and of the paths. And the Sounds mode tile. The panel itself is tools/panel_paint.py + tools/render_plates.py.
"""
import math
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
import panel_geom as G

HERE = Path(__file__).resolve().parent
BONE = (238, 236, 228)
SRC = G.SRC
BAR_FRAMES = 12                                # matches Morphz.cpp (kBarFrames)


@lru_cache(None)
def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


def spectrum_colour(t):
    """A colour of the run amber - rose - violet - teal, t = 0..1."""
    stops = G.SPECTRUM
    x = max(0.0, min(0.9999, t)) * (len(stops) - 1)
    i = int(x)
    f = x - i
    return tuple(int(round(a + (b - a) * f)) for a, b in zip(stops[i], stops[i + 1]))


# ---- the light table --------------------------------------------------------------------------------------------
def field(n=G.SQ):
    """Under the glass: A top left, B top right, C bottom left, D bottom right, blended like the sound. Each source
    sends rings out from its corner; where they cross is where the hybrids are."""
    s = 2
    m = n * s
    yy, xx = np.mgrid[0:m, 0:m].astype(np.float32) / (m - 1)
    w = [(1 - xx) * (1 - yy), xx * (1 - yy), (1 - xx) * yy, xx * yy]
    # sharpen the weights a little so each corner keeps its own colour for longer, then blend in linear light
    w = [wi ** 1.6 for wi in w]
    tot = sum(w)
    lin = lambda c: (np.array(c, np.float32) / 255.0) ** 2.2
    rgb = sum((wi / tot)[:, :, None] * lin(c)[None, None, :] for wi, c in zip(w, SRC))
    d = np.sqrt((xx - 0.5) ** 2 + (yy - 0.5) ** 2) / 0.7071
    light = 0.34 + 0.56 * d ** 1.3                                   # deep in the middle, lit at the corners
    rings = np.zeros_like(xx)
    for (cx, cy) in ((0, 0), (1, 0), (0, 1), (1, 1)):
        r = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
        rings += (0.5 + 0.5 * np.cos(r * 2 * math.pi * 9)) ** 10 * np.clip(1.0 - r / 0.95, 0, 1) ** 1.5
    grey = rgb.mean(axis=2, keepdims=True)
    rgb = np.clip(grey + (rgb - grey) * 1.25, 0, 1)                  # the mixes stay colours, not greys
    rgb = rgb * (light + 0.22 * rings)[:, :, None] + (0.02 * rings)[:, :, None]
    im = Image.fromarray((np.clip(rgb, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8), "RGB").convert("RGBA")
    over = Image.new("RGBA", im.size)
    od = ImageDraw.Draw(over)
    for k in range(1, 8):                                            # eight divisions: hairlines, the centre lines stronger
        p = round(k * (m - 1) / 8)
        a = 64 if k == 4 else 26
        od.line((p, 0, p, m), fill=(255, 255, 255, a), width=s)
        od.line((0, p, m, p), fill=(255, 255, 255, a), width=s)
    for kx in range(1, 8):                                           # and a dot where they cross
        for ky in range(1, 8):
            x, y = kx * (m - 1) / 8, ky * (m - 1) / 8
            r = 2.6 * s if (kx, ky) == (4, 4) else 1.6 * s
            od.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 255, 150))
    c = (m - 1) / 2
    od.ellipse((c - 20 * s, c - 20 * s, c + 20 * s, c + 20 * s), outline=(255, 255, 255, 70), width=s)
    f = font(46 * s, "black")                                        # each corner's letter, ghosted into the field
    for k, letter in enumerate("ABCD"):
        x = m - 34 * s if k % 2 else 34 * s
        y = m - 36 * s if k // 2 else 36 * s
        od.text((x, y), letter, font=f, fill=(255, 255, 255, 58), anchor="mm")
    im.alpha_composite(over)
    im = im.resize((n, n), Image.Resampling.LANCZOS)
    # glass: the frame's shade along the top and left, a soft glare across the upper left
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / (n - 1)
    shade = np.clip(1 - yy / 0.045, 0, 1) ** 1.6 * 150 + np.clip(1 - xx / 0.035, 0, 1) ** 1.6 * 110
    shade += np.clip(1 - (1 - yy) / 0.02, 0, 1) ** 2 * 50 + np.clip(1 - (1 - xx) / 0.02, 0, 1) ** 2 * 50
    glare = np.exp(-(((xx + yy * 0.55 - 0.42) / 0.10) ** 2)) * np.clip(1 - yy / 0.62, 0, 1) ** 1.5 * 34
    a = np.clip(shade + glare, 0, 255)
    white = glare / np.maximum(a, 1)
    im.alpha_composite(Image.fromarray(np.dstack([white * 235, white * 242, white * 255, a]).astype(np.uint8), "RGBA"))
    mask = Image.new("L", (n * 4, n * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, n * 4 - 1, n * 4 - 1), 7 * 4, fill=255)
    im.putalpha(mask.resize((n, n), Image.Resampling.LANCZOS))
    return im


def puck(size=76):
    """The player's puck: an ivory ring with a dark rim and four sight marks, clear in the middle."""
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    c = size * s / 2
    shadow = Image.new("RGBA", im.size)
    R = size * s * 0.40
    ImageDraw.Draw(shadow).ellipse((c - R, c - R + 3 * s, c + R, c + R + 3 * s), outline=(0, 0, 0, 150), width=int(size * s * 0.10))
    im.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(2.2 * s)))
    for r, col, wd in ((0.42, (12, 14, 22, 235), 0.13), (0.40, BONE + (255,), 0.08)):
        R = size * s * r
        d.ellipse((c - R, c - R, c + R, c + R), outline=col, width=int(size * s * wd))
    for k in range(4):
        a = math.pi / 2 * k
        p0, p1 = size * s * 0.12, size * s * 0.25
        d.line((c + p0 * math.cos(a), c + p0 * math.sin(a), c + p1 * math.cos(a), c + p1 * math.sin(a)), fill=BONE + (230,), width=int(1.6 * s))
    d.ellipse((c - 3 * s, c - 3 * s, c + 3 * s, c + 3 * s), fill=BONE + (255,))
    return im.resize((size, size), Image.Resampling.LANCZOS)


def live_puck(size=60):
    """Where the sound really is (after the path, envelope, wheel): a soft light under the glass."""
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    c = size * s / 2
    d.ellipse((c - 0.30 * size * s, c - 0.30 * size * s, c + 0.30 * size * s, c + 0.30 * size * s), fill=(255, 255, 255, 130))
    im = im.filter(ImageFilter.GaussianBlur(size * s * 0.09))
    d = ImageDraw.Draw(im)
    d.ellipse((c - 0.12 * size * s, c - 0.12 * size * s, c + 0.12 * size * s, c + 0.12 * size * s), fill=(255, 255, 255, 255))
    return im.resize((size, size), Image.Resampling.LANCZOS)


# ---- the analyser -----------------------------------------------------------------------------------------------
def bar_strip(colour):
    """One analyser bar: lit segments in its own colour (hotter towards the top), the rest just visible on the glass."""
    frames = []
    seg, gap = 4, 2
    rows = (G.BAR_H + gap) // (seg + gap)
    for f in range(BAR_FRAMES):
        im = Image.new("RGBA", (G.BAR_W, G.BAR_H))
        d = ImageDraw.Draw(im)
        lit = round(f / (BAR_FRAMES - 1) * rows)
        for r in range(rows):
            y1 = G.BAR_H - 1 - r * (seg + gap)
            t = r / max(1, rows - 1)
            col = tuple(min(255, int(c * (0.78 + 0.22 * t) + 255 * 0.30 * t * t)) for c in colour) + (255,) if r < lit \
                else tuple(int(c * 0.9) for c in colour) + (30,)
            d.rounded_rectangle((0, y1 - seg + 1, G.BAR_W - 1, y1), 1, fill=col)
        frames.append(im)
    return strip(frames)


# ---- a source model's picture -----------------------------------------------------------------------------------
def model_picture(model, w, h, colour):
    """Partials as lines over log frequency (their height = level in dB, two moments of the note), noise as a haze.
    Clear: it lies on the rendered glass."""
    s = 3
    im = Image.new("RGBA", (w * s, h * s))
    d = ImageDraw.Draw(im)
    lo, hi = math.log2(0.45), math.log2(70)

    def X(ratio):
        return (math.log2(max(ratio, 0.45)) - lo) / (hi - lo) * (w * s - 12 * s) + 6 * s

    def Y(a, top):
        db = 20 * math.log10(max(a, 1e-6) / top)
        return max(0.0, min(1.0, 1 + db / 48))
    frames = model["frames"]
    top = max(max(f["amp"]) for f in frames) or 1.0
    ntop = max(max(max(f["noise"]) for f in frames), top * 0.2)
    base = h * s - 3 * s
    noise = frames[2]["noise"]
    pts = [(6 * s, base)]
    for b, n in enumerate(noise):
        hz = 80 * 2 ** (b * 7.4 / 15)
        pts.append((X(hz / 110), base - Y(n, ntop) * (h * s - 8 * s) * 0.8))
    pts.append((w * s - 6 * s, base))
    if max(noise) > 1e-4:
        d.polygon(pts, fill=colour + (70,))
    for fi, alpha in ((3, 110), (1, 255)):
        for r, a in zip(model["ratio"], frames[fi]["amp"]):
            y = Y(a, top)
            if y > 0.02 and r < 70:
                x = X(r)
                d.line((x, base, x, base - y * (h * s - 8 * s)), fill=colour + (alpha,), width=2 * s if fi == 1 else s)
    d.line((4 * s, base + s, w * s - 4 * s, base + s), fill=colour + (90,), width=s)
    return im.resize((w, h), Image.Resampling.LANCZOS)


# ---- path shapes (mirrors pathPoint() in src/mz_engine.h) -------------------------------------------------------
def path_point(path, ph):
    s, c = math.sin(2 * math.pi * ph), math.cos(2 * math.pi * ph)
    if path == 1: return c, s
    if path == 2: return s, math.sin(4 * math.pi * ph)
    if path == 3: return max(-1, min(1, 1.7 * c)), max(-1, min(1, 1.7 * s))
    if path == 4: return s, s
    if path == 5: return s, 0
    if path == 6: return 0, s
    if path == 7:
        r = abs(math.sin(math.pi * ph))
        return r * math.cos(6 * math.pi * ph), r * math.sin(6 * math.pi * ph)
    if path == 8:
        return (0.6 * math.sin(2 * math.pi * ph) + 0.4 * math.sin(2 * math.pi * (2.618 * ph + 0.16)),
                0.6 * math.sin(2 * math.pi * (1.414 * ph + 0.32)) + 0.4 * math.sin(2 * math.pi * (0.618 * ph + 0.08)))
    return 0, 0


def path_icon(path, size, colour):
    """The path as the puck draws it, in a small square of its own (the table in little). Clear: it lies on glass."""
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((s, s, size * s - 1 - s, size * s - 1 - s), 5 * s, outline=colour + (90,), width=int(1.4 * s))
    c, r = size * s / 2, size * s * 0.33
    for k, src in enumerate(SRC):                               # the four corners, each its source's colour
        px, py = (1 if k % 2 else -1), (1 if k // 2 else -1)
        x, y = c + px * (size * s / 2 - 8 * s), c + py * (size * s / 2 - 8 * s)
        d.ellipse((x - 2.4 * s, y - 2.4 * s, x + 2.4 * s, y + 2.4 * s), fill=src + (255,))
    col = colour + (255,)
    if path == 0:
        d.ellipse((c - 3.5 * s, c - 3.5 * s, c + 3.5 * s, c + 3.5 * s), fill=col)
    elif path == 9:
        for px, py in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            d.rounded_rectangle((c + px * r * 0.7 - 4 * s, c - py * r * 0.7 - 4 * s, c + px * r * 0.7 + 4 * s, c - py * r * 0.7 + 4 * s), 2 * s, fill=col)
    else:
        span = 3.0 if path == 8 else 1.0
        pts = [path_point(path, span * k / 240) for k in range(241)]
        d.line([(c + x * r * 0.82, c - y * r * 0.82) for x, y in pts], fill=col, width=int(2.4 * s), joint="curve")
    return im.resize((size, size), Image.Resampling.LANCZOS)
