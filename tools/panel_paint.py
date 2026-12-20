"""panel_paint.py - the silk-screen print on Morphz's midnight-blue panel, one picture per page, drawn from code.

    python tools/panel_paint.py          writes tools/chassis/print_<page>.png (3 x screen pixels)

Ivory ink on midnight blue: the Greasy.wtf mark in the header, a thin frame with a header tab round every Q-Link
column, a ring of scale marks round every knob, the names and the notes. Where Culturez has one accent, Morphz has
its four source colours, used only where they mean something: the wordmark and the rule under the header run through
all four, the corner letters of the light table and the tabs of the SOURCES page each take their own.
Original lettering; no maker's marks but our own.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL = (20, 24, 46)
IVORY = (236, 230, 212)
SOFT = (164, 168, 182)
RULE = (58, 62, 80)
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def width(s, size, track=0.0, kind="semi"):
    f = font(size, kind)
    return sum(f.getlength(c) for c in s) / S + track * (len(s) - 1) if track else f.getlength(s) / S


def text(d, x, y, s, size, fill=IVORY, anchor="lm", track=0.0, kind="semi"):
    """Text at screen pixel x, y. Returns its width in screen pixels."""
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = width(s, size, track, kind)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def spectrum(n, shade=1.0):
    """n colours running through the four sources, left to right."""
    stops = np.array(G.SPECTRUM, np.float32)
    t = np.linspace(0, len(stops) - 1.0001, n)
    i = t.astype(int)
    f = (t - i)[:, None]
    return np.clip((stops[i] * (1 - f) + stops[i + 1] * f) * shade, 0, 255).astype(np.uint8)


def spectrum_fill(im, mask, x0, y0):
    """Lay the spectrum through a mask (L image) at image pixel x0, y0."""
    row = spectrum(mask.width)
    band = Image.fromarray(np.repeat(row[None, :, :], mask.height, 0), "RGB")
    im.paste(band, (int(x0), int(y0)), mask)


def frame(d, box, title, tab=IVORY):
    """A thin rounded frame; its title sits in a tab at the top left, dark letters on light."""
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    w = width(title, 19, 1.8)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=tab)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=tab)          # square where it meets the frame
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=tab)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, PANEL, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    """Scale marks round a knob: eleven (the ends and the middle longer), or one per choice of a short list."""
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 9 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or steps
        r0, r1 = r + 5, r + (12 if major else 9.5)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r0, r1)]
        col = G.ICE if bipolar and n % 2 == 1 and i == n // 2 else IVORY if major else SOFT
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=col, width=int((2.2 if major else 1.5) * S))


def wordmark(im, x, y):
    """The Morphz logo (tools/brand/morphz_wordmark_mask.png, from morphz_logo_opt3.jpg: heavy serif M-o-r, thin p-h-z),
    in the same ivory as the rest of the header. Returns the right edge."""
    src = Image.open(os.path.join(HERE, "brand", "morphz_wordmark_mask.png")).convert("L")
    k = 0.11 * S                                            # the M is about 23 px tall on the screen
    mask = src.resize((int(src.width * k), int(src.height * k)), Image.LANCZOS)
    base = 222 * k                                          # baseline row of the M inside the mask
    im.paste(Image.new("RGB", mask.size, IVORY), (int((x - 2) * S), int((y + 10.5) * S - base)), mask)
    return x - 2 + mask.width / S


def header(im, d, page):
    gc_mark.stamp(im, 64 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, IVORY)
    x = wordmark(im, 182, G.HEADER_Y - 1) + 22
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 74, G.HEADER_Y, page, 22, IVORY, "rm", 3.2)
    px = G.W - 74 - w - 14                                  # four pips, one a source, where Culturez has its lamp
    for k, c in enumerate(G.SRC):
        cx = px - 10 * (3 - k) - 4
        d.ellipse([(cx - 3.5) * S, (G.HEADER_Y - 3.5) * S, (cx + 3.5) * S, (G.HEADER_Y + 3.5) * S], fill=c)
    row = spectrum((G.W - 88) * S, 0.62)                    # the rule under the header: the spectrum, turned down
    im.paste(Image.fromarray(np.repeat(row[None, :, :], int(1.5 * S), 0), "RGB"), (44 * S, int(56.4 * S)))


def paint(page):
    im = Image.new("RGB", (G.W * S, G.H * S), PANEL)
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for c, (caption, box, col) in enumerate(G.columns(page)):
        frame(d, box, caption, G.SRC[c] if page == "SOURCES" else IVORY)
    if page == "MORPH":
        for s, letter in enumerate("ABCD"):
            x, y, anchor = G.corner(s)["letter"]
            text(d, x, y - 1, letter, 27, G.SRC[s], anchor, 0, "black")
    for i, cell in G.cells(page):
        p = G.parts(cell)
        par = panel.params[i]
        choices = len(par[7]) if par[6] == "choice" else 0
        scale(d, p["knob"][0], p["knob"][1], par[3] == -par[4], choices)
        name = G.short(i)
        assert width(name, 22, 1.5) <= cell[2] - p["name"][0] + 2, "name too wide: " + name
        text(d, p["name"][0], p["name"][1], name, 22, IVORY, "lm", 1.5)
    for box, title, x, y, lines in G.notes(page):
        if box:
            frame(d, box, title)
        for line in lines:
            assert width(line, 22, 0.2, "medium") <= G.layout(page)[1] - 28, "note too wide: " + line
            text(d, x, y, line, 22, SOFT, "lm", 0.2, "medium")
            y += 29
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for page in G.PAGES:
        paint(page)
    print("print: %d pages" % len(G.PAGES))
