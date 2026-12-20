"""panel_geom.py - where everything sits on Morphz's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py (the parameter contract).

The bake's camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen
and a point of the panel's top lands exactly where it is written here. Only things that stand up shift upwards, by
height * sin(TILT) * PPU pixels (a knob's cap: about 9 px).

The instrument (Culturez's sister, the same bench made for light instead of life): a midnight-blue panel between two
honey-maple cheeks. Every Q-Link column is a printed frame with a header tab; in it up to four cells, each a knob with
a satin aluminium cap on the left, its name in print and its live value in a small glass read-out. MORPH adds the
light table on the left (a square of glass in a nickel frame: the four sources' colours running into each other, a
jewel lamp for each corner) and the analyser window over its three columns.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))    # a circle on the panel is this much flatter on the screen
PANEL_Z = 0.42                    # top of the panel over the chassis
CHEEK = 36                        # each wooden cheek, in screen pixels
KNOB = (0.33, 0.37)               # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.56                        # the aluminium cap's radius, in skirt radii
SWEEP = 270.0                     # a knob's travel in degrees, centred on 12 o'clock

HEADER_Y = 32                     # centre line of the header print
COL_BOT = 620                     # bottom of every column's printed frame
TAB_H = 26                        # its header tab
WIN_H = 42                        # a read-out's glass

SRC = [(244, 176, 84), (236, 112, 146), (84, 204, 184), (146, 138, 246)]      # A amber, B rose, C teal, D violet
SPECTRUM = [SRC[0], SRC[1], SRC[3], SRC[2]]                                    # the order they run in, left to right
ICE = (178, 228, 255)             # live values

# page -> x of the first column, column width, gap, top of the frames, top of the first cell, row pitch, cell height
LAYOUT = {
    "MORPH": (550, 223, 8, 158, 192, 107, 102),
    "SOURCES": (44, 292, 8, 64, 182, 108, 104),
}
PLAIN = (44, 292, 8, 64, 98, 129, 124)


def layout(page):
    return LAYOUT.get(page, PLAIN)


def cell_rect(page, c, r):
    x0, w, gap, _, row0, pitch, ch = layout(page)
    x = x0 + (w + gap) * c
    return (x + 5, row0 + pitch * r, x + w - 5, row0 + pitch * r + ch)


def parts(cell):
    """Where a cell's parts are: knob centre on the panel, the name's left-middle point, the read-out's glass."""
    x0, y0, x1, y1 = cell
    d = (y1 - y0 - 124) // 2          # the shorter cells of MORPH and SOURCES keep the same picture, closed up
    return dict(knob=(x0 + 50, y0 + 66 + d), name=(x0 + 104, y0 + 36 + d), window=(x0 + 100, y0 + 56 + d, x1 - 5, y0 + 56 + d + WIN_H))


# ---- MORPH's light table and analyser --------------------------------------------------------------------------------
SQ = 468                          # the glass: square on the screen
TABLE = (56, 100, 56 + SQ, 100 + SQ)
TABLE_FRAME = 10                  # the nickel frame round it
LABEL_Y = (75, 599)               # the corner names: above and below the table


def corner(s):
    """Source s (0-3 = A B C D): its lamp's centre, where its letter is printed and its name's box and side."""
    right, low = s % 2, s // 2
    y = LABEL_Y[low]
    if right:
        return dict(lamp=(TABLE[2] - 9, y), letter=(TABLE[2] - 26, y, "rm"), name=(TABLE[2] - 54 - 190, y - 16, 190, 32), just="right")
    return dict(lamp=(TABLE[0] + 9, y), letter=(TABLE[0] + 26, y, "lm"), name=(TABLE[0] + 54, y - 16, 190, 32), just="left")


ANALYSER = (550, 66, 1235, 148)   # the glass over MORPH's columns
BAR_W, BAR_H = 30, 66             # one of the sixteen bars in it
PATH_ICON = 66                    # the picture of the path, at its right end


def bar_xy(b):
    x0, y0, x1, y1 = ANALYSER
    step = (x1 - x0 - 24 - PATH_ICON - 22) / float(panel.BARS)
    return (int(round(x0 + 12 + step * b + (step - BAR_W) / 2.0)), y0 + (y1 - y0 - BAR_H) // 2)


def path_xy():
    x0, y0, x1, y1 = ANALYSER
    return (x1 - 12 - PATH_ICON, y0 + (y1 - y0 - PATH_ICON) // 2)


def model_window(c):
    """SOURCES: the glass over a column's cells that shows the source's partials."""
    x0, w, gap, top, row0, _, _ = layout("SOURCES")
    x = x0 + (w + gap) * c
    return (x + 14, top + TAB_H + 10, x + w - 14, row0 - 10)


# ---- what is on each page -------------------------------------------------------------------------------------------
PAGES = ["MORPH", "SOURCES", "SHAPE", "ENV", "FX", "PLAY"]       # one function key each, in this order
SUBTITLE = {
    "MORPH": "additive morphing: four sources, one puck",
    "SOURCES": "sources: what sits at each corner",
    "SHAPE": "shape: harmonics, spectral filter, voice",
    "ENV": "envelopes, LFO and routing",
    "FX": "effects",
    "PLAY": "playing",
}
# Notes: (column, lines). A column the page does not have becomes a frame of its own (first line = its title);
# otherwise the lines go under that column's cells.
NOTES = {
    "SHAPE": [(3, ["NOTES", "All of this works on the", "partials themselves: no filter", "circuits, so nothing aliases.", "",
                   "Stretch pulls the partials", "apart (bells) or together.", "Drift lets each one wander.", "",
                   "The filter is a spectral", "low-pass: Cutoff 100 % is", "fully open.", "",
                   "Formant (MORPH page) moves", "the body of the sound", "without moving its pitch."])],
    "FX": [(3, ["Width 0 % is mono.", "Delay follows the MPC's", "tempo. Volume is on the", "MORPH page."])],
    "PLAY": [(1, ["Mod wheel (CC 1).", "Morph X / Y push the puck,", "Bright and Cutoff open the", "sound, Vibrato adds the LFO."]),
             (2, ["Channel pressure, also called", "aftertouch, from the pads or", "keys, to the same five places."]),
             (3, ["HOW IT WORKS", "Four sources sit at the", "corners of the square. The", "puck is not a crossfade: it",
                  "blends their partials,", "tunings, noise and timing", "into one new sound.", "",
                  "PATH moves the puck by", "itself, free or in time with", "the MPC. The soft light",
                  "shows where the sound is.", "",
                  "Start: Free = one path for", "all notes, Note = each note", "its own, Once = one run."])],
}
PREFIX = ("Amp ", "Mod ", "Path ", "Chorus ", "Delay ", "Reverb ", "A ", "B ", "C ", "D ", "LFO ", "Filter ", "Noise ", "Vowel ")


def short(i):
    """A cell's printed name drops the column's own word: 'Amp Attack' under AMP ENVELOPE reads 'ATTACK'."""
    n = panel.params[i][1]
    for pre in PREFIX:
        if n.startswith(pre) and len(n) > len(pre):
            n = n[len(pre):]
            break
    return n.upper()


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    x0, w, gap, top, _, _, _ = layout(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, top, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    """Every knob cell of a page: (parameter index, cell rectangle)."""
    return [q for _, _, col in columns(page) for q in col]


def windows(page):
    """The page's larger panes of glass (the read-outs come with the cells)."""
    if page == "MORPH":
        return [ANALYSER]
    if page == "SOURCES":
        return [model_window(c) for c in range(4)]
    return []


def notes(page):
    """(frame rectangle or None, title or None, x, first baseline y, lines) for each block of notes."""
    x0, w, gap, top, row0, pitch, _ = layout(page)
    n = len(panel.pages[page])
    out = []
    for c, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, top, x + w, COL_BOT), lines[0], x + 16, top + 58, lines[1:]))
        else:
            rows = len(panel.pages[page][c][1])
            out.append((None, None, x + 16, row0 + pitch * rows + 22, lines))
    return out
