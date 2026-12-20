"""Morphz skin: the live parts on top of the rendered instrument.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The pages are 3D plates baked once with Blender (tools/panel_paint.py, then tools/render_plates.py -> tools/chassis/,
checked in). This script needs only Pillow + NumPy and writes skins/ (TUI.json, Q-Links.json, PNGs):

  knobs        the plate holds the knob; one film strip holds the dark line engraved in its aluminium cap (handbook
               shared/knob_indent_line.py, copied into tools/)
  read-outs    the plate holds the glass; the live value is a Label on it
  light table  the field of four colours lies under the rendered glass (in the page picture); on it the live light (a
               display-only XY pad on Live X / Y) and the player's puck (an XY pad on Morph X / Y)
  analyser     sixteen bars on the display parameters Bar 1-16, each in its own colour, and a picture of the path
  SOURCES      a picture of each source's model in the window over its column; that column's values in its colour

Six function keys, every page in vertical Q-Link columns (top knob = top control); the page lists and the parameter
order come from tools/panel.py, every position from tools/panel_geom.py, the model pictures from build/models.json
(written by the probe). Q-Links.json is the same as in 0.1.0.
"""
import argparse, json, os, sys
from pathlib import Path
from PIL import Image, ImageDraw
here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data, overlay_component, \
    knob_overlay_data, dump_json
import art, panel, gc_mark                              # gc_mark: the Greasy.wtf mark is printed by panel_paint.py
import panel_geom as G
from knob_indent_line import indent_line_strip

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path); ap.add_argument("out", type=Path); ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)
P = json.loads(args.params.read_text())["params"]
assert len(P) == len(panel.params) and all(p["name"] == q[1] for p, q in zip(P, panel.params)), "panel.py and the build disagree"
MODELS = json.loads((args.params.parent / "models.json").read_text())
assert [m["name"] for m in MODELS] == panel.MODELS
ID = panel.ID
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text())
ICE = G.ICE                       # live values
KNOB_BOX = 72                     # the pointer strip's frame: the whole knob is the drag area
POINTER_FRAMES = 101
VALUE_SIZE = 28
SHOW = {ID["livex"]: 0.68, ID["livey"]: 0.66}                      # what the previews show for the live pictures
SHOW.update({ID["bar%d" % (b + 1)]: v / 11 for b, v in enumerate([10, 9, 9, 7, 8, 6, 7, 5, 6, 4, 5, 3, 3, 2, 2, 1])})


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def norm(i): return SHOW.get(i, P[i]["default"])
def shown(i): return (P[i]["display"] + " " + P[i]["label"]).strip()
def tint(c, k=0.30): return tuple(int(round(v + (255 - v) * k)) for v in c)       # a source's colour as lit text


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff141722")}
tabs, links, touch = [], [], []
ACTS = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", "knob overlay"),
        action("Enter Pressed", "Show Overlay", "Data", "knob overlay")]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def value_label(col, size, just="left"):
    return obj(("version", 1), ("textStyle", obj(("version", 1), ("font", obj(("version", 1), ("name", "Titillium Web"),
               ("style", "SemiBold"), ("height", float(size)))), ("colour", argb(col)),
               ("justification", just + " verticallyCentred"), ("case", "Original"))), ("type", "Value"), ("handleName", "Data"))


def focus(w, h, col):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(col)),
                 ("backgroundInset", 1.), ("outlineThickness", 2.)), rect(0, 0, w, h), "No", "Show", "WhenFocussed")


def picture(name, file, frames, i, x, y):
    """A film strip that shows a parameter (no touch)."""
    im = assets[file]
    w, h = im.width, im.height // frames
    data = obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", file), ("numFrames", frames), ("handleName", "Data"))
    kids.append(entry(name, "Image", data, rect(x, y, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
    fg.alpha_composite(frame_of(file, frames, norm(i)), (int(x), int(y)))


def pointer_strip():
    """The cap's dark line, turning in the plate's own tilt. One strip serves every knob: the camera is orthographic."""
    c = KNOB_BOX / 2.0
    return indent_line_strip(KNOB_BOX, POINTER_FRAMES, (c, c + PTR["dy"]), (PTR["rx"], 0), (0, -PTR["ry"]), sweep=G.SWEEP,
                             rho=(0.14, 0.92), width=0.20, depth=1.0, paint=(20, 22, 30))


def glow(q, col, lo=14, hi=32):
    """A pane of glass with its lamp on: a faint wash of the light's colour, darker at the top where the rim shades it."""
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    wash = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(wash)
    c = tuple(int(v * 0.42) for v in col)
    for y in range(h):
        d.line([0, y, w, y], fill=c + (int(lo + (hi - lo) * y / (h - 1.0)),))
    d.line([0, 0, w, 0], fill=(0, 0, 0, 120))
    d.line([0, 1, w, 1], fill=(0, 0, 0, 60))
    bg.alpha_composite(wash, (x0, y0))


def live_text(x, y, w, h, s, size, col, just="left"):
    """Preview only: roughly what the MPC's own value label will show."""
    f = art.font(int(round(size * .72)), "bold")
    if just == "right":
        ImageDraw.Draw(fg).text((x + w, y + h / 2), s, font=f, fill=col, anchor="rm")
    else:
        ImageDraw.Draw(fg).text((x, y + h / 2), s, font=f, fill=col, anchor="lm")


def cell(i, q, col=ICE):
    """One knob with its live value: the whole cell selects its Q-Link column, the knob's own box turns it."""
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    p = G.parts(q)
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    file = asset("pointer.png", pointer_strip)
    text_w = wx1 - wx0 - 12
    key = "cell %d %d %s" % (w, h, argb(col))
    if key not in defs:
        defs[key] = comp(ACTS, [focus(w, h, col),
                                entry("knob", "Knob", knob_filmstrip_data(file, POINTER_FRAMES),
                                      rect(kx - x0 - KNOB_BOX / 2, ky - y0 - KNOB_BOX / 2, KNOB_BOX, KNOB_BOX), "No", "Show", "Always"),
                                entry("value", "Label", value_label(col, VALUE_SIZE), rect(wx0 - x0 + 9, wy0 - y0, text_w, wy1 - wy0),
                                      "No", "Show", "Always")], "00000000")
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always",
                      remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    glow(p["window"], col)
    live_text(wx0 + 9, wy0, text_w, wy1 - wy0, shown(i), VALUE_SIZE, col)
    fg.alpha_composite(frame_of(file, POINTER_FRAMES, norm(i)), (int(kx - KNOB_BOX / 2), int(ky - KNOB_BOX / 2)))


# ---- page plumbing -------------------------------------------------------------------------------------------
def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % name.lower())).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes):
    num = len(tabs)
    assert G.PAGES[num] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", num), ("fnKeySubIndex", 0),
                    ("componentDefinition", comp([], kids, "ff17191c", bg_image=file)), ("qlinkBoundsData", boxes)))
    links.append(obj(("Tab", num + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy(); im.alpha_composite(fg)
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (num + 1, name)))
    if num == 0:        # the Sounds mode tile is cut from the light table
        x0, y0, x1, y1 = G.TABLE
        th = int(G.SQ * 110 / 270)
        im.crop((x0, y0 + (G.SQ - th) // 2 + 40, x1, y0 + (G.SQ - th) // 2 + 40 + th)).convert("RGB").save(args.params.parent / "tile_art.png")
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(60, 200, 110), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (num + 1, name)))


def light_table():
    """MORPH's left side: the field under the glass, the corner names, the live light and the puck."""
    x0, y0, x1, y1 = G.TABLE
    field = art.field()
    field.putalpha(field.getchannel("A").point(lambda v: v * 240 // 255))       # a little of the rendered glass shows through
    bg.alpha_composite(field, (x0, y0))
    for s, letter in enumerate("ABCD"):                                         # the model at each corner, in its colour
        c = G.corner(s)
        nx, ny, nw, nh = c["name"]
        col = tint(G.SRC[s])
        kids.append(entry("corner " + letter, "Label", value_label(col, 27, c["just"]), rect(nx, ny, nw, nh), "No", "Show", "Always",
                          remap=[("Data", handle(ID["model" + letter]))]))
        live_text(nx, ny, nw, nh, shown(ID["model" + letter]), 27, col, c["just"])
    asset("live.png", art.live_puck); asset("puck.png", art.puck)
    pad = lambda x, yv, image: obj(("version", 1), ("xPositionHandle", handle(x)), ("yPositionHandle", handle(yv)), ("image", image))
    defs["live pad"] = comp([], [entry("pad", "XYPad", pad(ID["livex"], ID["livey"], "live.png"), rect(0, 0, G.SQ, G.SQ),
                                       "No", "Show", "Always")], "00000000", ignore_mouse=True)
    kids.append(entry("live", "live pad", obj(("version", 1), ("handleName", "Data")), rect(x0, y0, G.SQ, G.SQ), "No", "Show", "Always"))
    kids.append(entry("morph pad", "XYPad", pad(ID["mx"], ID["my"], "puck.png"), rect(x0, y0, G.SQ, G.SQ), "No", "Show", "Always"))
    touch.append((len(tabs), "morph pad", x0, y0, G.SQ, G.SQ))
    for file, ix, iy in (("live.png", "livex", "livey"), ("puck.png", "mx", "my")):
        im = assets[file]
        fg.alpha_composite(im, (int(x0 + norm(ID[ix]) * G.SQ - im.width / 2), int(y0 + (1 - norm(ID[iy])) * G.SQ - im.height / 2)))


def analyser():
    """Over MORPH's columns: the live spectrum, each bar in its place in the run of colours, and the path's picture."""
    glow(G.ANALYSER, ICE, 8, 22)
    for b in range(panel.BARS):
        file = asset("bar_%02d.png" % (b + 1), lambda: art.bar_strip(art.spectrum_colour(b / (panel.BARS - 1.0))))
        picture("bar %d" % (b + 1), file, art.BAR_FRAMES, ID["bar1"] + b, *G.bar_xy(b))
    px, py = G.path_xy()
    ImageDraw.Draw(bg).line([px - 12, G.ANALYSER[1] + 10, px - 12, G.ANALYSER[3] - 10], fill=(70, 84, 104, 255))
    n = len(panel.PATHS)
    file = asset("path_icon.png", lambda: art.strip([art.path_icon(k, G.PATH_ICON, ICE) for k in range(n)]))
    picture("path picture", file, n, ID["path"], px, py)


def model_windows():
    """SOURCES: each source's model drawn in the window over its column."""
    for c, (caption, ids) in enumerate(panel.pages["SOURCES"]):
        x0, y0, x1, y1 = G.model_window(c)
        glow((x0, y0, x1, y1), G.SRC[c], 10, 26)
        w, h = x1 - x0 - 8, y1 - y0 - 8
        file = asset("model_%s.png" % "ABCD"[c], lambda: art.strip([art.model_picture(m, w, h, tint(G.SRC[c], 0.12)) for m in MODELS]))
        picture("picture " + "ABCD"[c], file, len(MODELS), ids[0], x0 + 4, y0 + 4)


def page(name):
    begin(name)
    if name == "MORPH":
        light_table()
        analyser()
    if name == "SOURCES":
        model_windows()
    _, _, _, _, row0, pitch, ch = G.layout(name)
    groups, boxes = [], []
    for c, (caption, (fx0, fy0, fx1, fy1), col) in enumerate(G.columns(name)):
        for i, q in col:
            cell(i, q, tint(G.SRC[c]) if name == "SOURCES" else ICE)
        groups.append([i for i, _ in col])
        boxes.append(rect(fx0 + 3, row0 - 3, fx1 - fx0 - 6, pitch * (len(col) - 1) + ch + 6))
    finish(name, groups, boxes)


for name in G.PAGES:
    page(name)

# The 16 knobs in the MPC's Program mode: the same columns as the MORPH page, then filter and space.
PROGRAM_MODE = [["mx", "my", "psize", "prate"], ["bright", "formant", "time", "volume"],
                ["cutoff", "peak", "fenv", "drift"], ["aatk", "arel", "rmix", "chorus"]]

# ---- checks ---------------------------------------------------------------------------------------------------
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]; tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))
placed = {n for _, n, *_ in touch}
missing = [p[1] for p in panel.params[:panel.SOUND] if p[1] not in placed]
assert not missing, "not on any page: %s" % missing
assert len(tabs) == len(G.PAGES)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
print("skin: %d images, film strips and pictures unpack to %.1f MB (pages %.1f MB)" %
      (len(assets), total / 1e6, len(tabs) * 1280 * 628 * 4 / 1e6))
strings = [obj(("key", handle(p["index"])), ("value", p["choices"])) for p in P if p["choices"] and panel.params[p["index"]][6] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(("version", 1), ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions",
          [obj(("key", k), ("value", v)) for k, v in defs.items()]))), ("replacementStrings", strings), ("info", info), ("tabs", tabs))
q = obj(("version", 4), ("info", info), ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
        ("Program Mode Q-Links", qmap([[ID[k] for k in col] for col in PROGRAM_MODE])))
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf8")
