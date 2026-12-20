"""One ordered contract for Morphz: the parameter list (order and ids are permanent once released), which page and
Q-Link column each parameter is on, and src/mz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/mz_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.2.0"
DESCRIPTION = ("Additive morphing synthesizer. Four spectral sources, each 64 partials and 16 noise bands that change "
               "over a note, sit at the corners of a square; the puck does not crossfade them, it interpolates their "
               "harmonics, partial tunings, noise and timing into hybrids. Motion paths move the puck in time with the "
               "MPC. Spectral filter, vowel and formant shaping, two envelopes, LFO, chorus, delay and reverb.")
root = pathlib.Path(__file__).resolve().parents[1]

MODELS = ["Saw", "Square", "Pulse", "Pure", "Strings", "Cello", "Choir Ah", "Choir Oo", "Choir Ee", "Breath", "Flute",
          "Reed", "Brass", "Tine", "Hammer", "Organ", "Pipe", "Pluck", "Nylon", "Bell", "Glass", "Chime", "Gong",
          "Mallet", "Vibes", "Hollow", "Shimmer", "Vox Sweep", "Metal Pad", "Sub", "Fifths", "Air"]
PATHS = ["Off", "Circle", "Eight", "Corners", "Diagonal", "Sweep X", "Sweep Y", "Spiral", "Drift", "Steps"]
SYNC = ["Free", "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16"]
DIVS = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]
DEST = ["Vibrato", "Morph X", "Morph Y", "Bright", "Cutoff"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)


def page(label):
    global cols
    cols = pages[label] = []


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


def adsr(pre, name, a, d, s, r):
    add(pre + "atk", name + " Attack", a, 1, 8000, "ms", "log")
    add(pre + "dec", name + " Decay", d, 5, 10000, "ms", "log")
    add(pre + "sus", name + " Sustain", s)
    add(pre + "rel", name + " Release", r, 5, 12000, "ms", "log")


# Parameter 0 is the master volume: the MPC nudges parameter 0 on every load.
page("MORPH")
col("SOUND")
add("volume", "Volume", -8, -40, 6, "dB", dec=1)
page("MORPH")       # (re-opened below so the columns come out in screen order; indices stay in this order)
cols_morph = pages["MORPH"]
col("MORPH")
add("mx", "Morph X", 50)
add("my", "Morph Y", 50)
add("psize", "Path Size", 40)
add("prate", "Path Rate", 0.2, 0.02, 8, "Hz", "log", dec=2)
col("PATH")
choice("path", "Path", PATHS, 1)
choice("psync", "Path Sync", SYNC, 0)
choice("ptrig", "Path Start", ["Free", "Note", "Once"], 0)
add("protate", "Path Turn", 0, 0, 360, "deg")
col("SOUND")
add("bright", "Bright", 0, -100, 100)
add("formant", "Formant", 0, -12, 12, "st", dec=1)
add("time", "Time", 1, 0.1, 10, "x", "log", dec=2)
pages["MORPH"] = [("MORPH", [1, 2, 3, 4]), ("PATH", [5, 6, 7, 8]), ("SOUND", [9, 10, 11, 0])]

page("SOURCES")
for n, (letter, model) in enumerate(zip("ABCD", (4, 6, 19, 26))):
    col("SOURCE " + letter)
    choice("model" + letter, letter + " Model", MODELS, model)
    add("level" + letter, letter + " Level", 100)
    add("tune" + letter, letter + " Tune", 0, -24, 24, "st", "int")
    add("tone" + letter, letter + " Tone", 0, -100, 100)

page("SHAPE")
col("HARMONICS")
add("oddeven", "Odd Even", 0, -100, 100)
add("stretch", "Stretch", 0, -100, 100)
add("drift", "Drift", 25)
add("spread", "Spread", 60)
col("FILTER")
add("cutoff", "Cutoff", 100)
add("peak", "Peak", 0)
add("fenv", "Filter Env", 0, -100, 100)
add("fkey", "Filter Key", 50)
col("VOICE")
add("vowel", "Vowel", 0, 0, 100, "")
add("vowelmix", "Vowel Mix", 0)
add("noise", "Noise", 100, 0, 200)
add("ncolor", "Noise Tone", 0, -100, 100)

page("ENV")
col("AMP ENVELOPE")
adsr("a", "Amp", 8, 900, 100, 500)
col("MOD ENVELOPE")
adsr("m", "Mod", 8, 700, 0, 500)
col("LFO")
add("lforate", "LFO Rate", 5, 0.05, 20, "Hz", "log", dec=2)
add("vibrato", "Vibrato", 0)
add("wobble", "Wobble", 0)
add("lfodelay", "LFO Delay", 200, 0, 3000, "ms")
col("ROUTING")
add("envx", "Env to X", 0, -100, 100)
add("envy", "Env to Y", 0, -100, 100)
add("velbright", "Vel Bright", 30)
add("vellevel", "Vel Level", 60)

page("FX")
col("CHORUS")
add("chorus", "Chorus", 20)
add("chrate", "Chorus Rate", 0.5, 0.05, 8, "Hz", "log", dec=2)
add("chdepth", "Chorus Depth", 50)
add("width", "Width", 100, 0, 200)
col("DELAY")
add("dmix", "Delay", 0)
choice("dtime", "Delay Time", DIVS, 3)
add("dfb", "Delay Repeat", 40, 0, 95)
add("dtone", "Delay Tone", 60)
col("REVERB")
add("rmix", "Reverb", 25)
add("rsize", "Reverb Size", 60)
add("rdamp", "Reverb Damp", 45)
add("rmod", "Reverb Mod", 30)
col("TONE")
add("drive", "Drive", 0)
add("low", "Low", 0, -12, 12, "dB", dec=1)
add("high", "High", 0, -12, 12, "dB", dec=1)

page("PLAY")
col("KEYS")
choice("voices", "Voices", ["Mono", "Legato", "4", "8", "12"], 3)
add("glide", "Glide", 0, 0, 2000, "ms")
add("bend", "Bend", 2, 1, 24, "st", "int")
add("tune", "Fine Tune", 0, -100, 100, "ct")
col("WHEEL")
choice("wheel", "Wheel", DEST, 0)
add("wheelamt", "Wheel Amt", 50, -100, 100)
col("PRESSURE")
choice("touch", "Pressure", DEST, 3)
add("touchamt", "Press Amt", 0, -100, 100)

# Display parameters, appended after the sound. Read-only pictures (the moving puck, the live spectrum): not on a
# Q-Link, not automatable, no value text. The engine sets them (Morphz.cpp, show()); the skin binds pictures to them.
BARS = 16
page("LIVE")
col("LIVE")
add("livex", "Live X", 0.5, 0, 1, "")
add("livey", "Live Y", 0.5, 0, 1, "")
for i in range(BARS):
    add("bar%d" % (i + 1), "Bar %d" % (i + 1), 0, 0, 1, "")

ID = {p[0]: i for i, p in enumerate(params)}
SOUND = ID["livex"]      # number of sound parameters (programs set these)


def generate():
    p = json.loads((root / "plugin.json").read_text())
    p.update(version=VERSION, uid="Mrpz", url="https://greasy.wtf/cratez", description=DESCRIPTION)
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n")
    enum = ", ".join("k" + a[0] for a in params)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace mz {", "enum Param { " + enum + ", Count };",
           "constexpr int kSound = k%s, kBars = %d, kModels = %d;" % (params[SOUND][0], BARS, len(MODELS)),
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,"%s"' % (lo, hi, v, u)
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/mz_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}", "}"]) + "\n")
    print("panel: %d parameters (%d sound + %d display), %d pages" % (len(params), SOUND, len(params) - SOUND, len(pages) - 1))


if __name__ == "__main__":
    generate()
