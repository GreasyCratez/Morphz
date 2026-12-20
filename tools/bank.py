"""Morphz factory programs: the source of truth. Writes src/mz_bank.h.

    python tools/bank.py            write the header (uses tools/bank_levels.json when it is there)
    python tools/bank.py --level    read build/levels.txt (written by the probe) and store a Volume for every program
                                    so they all play at the same loudness, then write the header

A program is a name plus the parameters that differ from the defaults (ids from tools/panel.py). Names are moods and
materials, never brands or artists.
"""
import json, sys, pathlib
import panel

root = pathlib.Path(__file__).resolve().parents[1]
M = {n: i for i, n in enumerate(panel.MODELS)}
PATH = {n: i for i, n in enumerate(panel.PATHS)}
SYNC = {n: i for i, n in enumerate(panel.SYNC)}
DIV = {n: i for i, n in enumerate(panel.DIVS)}
DEST = {n: i for i, n in enumerate(panel.DEST)}
TRIG = {"Free": 0, "Note": 1, "Once": 2}
VOICES = {"Mono": 0, "Legato": 1, "4": 2, "8": 3, "12": 4}
TARGET_DB = -19.0       # RMS of the probe's four-note chord


def src(a, b, c, d):
    return dict(modelA=M[a], modelB=M[b], modelC=M[c], modelD=M[d])


def prog(name, sources, **kw):
    v = src(*sources)
    for k, x in kw.items():
        if k == "path": x = PATH[x]
        if k == "psync": x = SYNC[x]
        if k == "ptrig": x = TRIG[x]
        if k == "dtime": x = DIV[x]
        if k in ("wheel", "touch"): x = DEST[x]
        if k == "voices": x = VOICES[x]
        assert k in panel.ID, k
        v[k] = x
    return name, v


PROGRAMS = [
    # ---- pads that move ----
    prog("First Light", ("Strings", "Choir Ah", "Bell", "Shimmer"), path="Circle", psize=45, prate=0.18, aatk=60, arel=900,
         rmix=30, chorus=20),
    prog("Glass Cathedral", ("Glass", "Choir Oo", "Chime", "Shimmer"), path="Drift", psize=70, prate=0.12, aatk=300,
         arel=2500, rmix=45, rsize=80, drift=35),
    prog("Velvet Section", ("Strings", "Cello", "Strings", "Brass"), tuneC=-12, my=70, path="Sweep X", psize=40, prate=0.15,
         aatk=120, arel=700, chorus=35, rmix=28, bright=-10),
    prog("Choir Circle", ("Choir Ah", "Choir Ee", "Choir Oo", "Vox Sweep"), path="Circle", psize=85, prate=0.1, aatk=150,
         arel=900, rmix=35, drift=40),
    prog("Hollow Tide", ("Hollow", "Shimmer", "Pulse", "Fifths"), path="Eight", psize=90, prate=0.08, aatk=400, arel=2000,
         rmix=40, chorus=30),
    prog("Metal Sky", ("Metal Pad", "Gong", "Shimmer", "Air"), path="Drift", psize=70, prate=0.1, stretch=20, aatk=600,
         arel=3500, rmix=50, rsize=85),
    prog("Slow Aurora", ("Shimmer", "Choir Oo", "Strings", "Glass"), path="Spiral", psize=100, prate=0.05, time=3,
         aatk=1500, arel=5000, rmix=55, rsize=78, drift=50),
    prog("Warm Blanket", ("Saw", "Strings", "Cello", "Choir Oo"), bright=-25, cutoff=62, fkey=60, aatk=250, arel=1400,
         chorus=45, path="Drift", psize=35, prate=0.14, rmix=30),
    prog("Fifth Season", ("Fifths", "Shimmer", "Organ", "Metal Pad"), tuneB=7, path="Circle", psize=70, prate=0.07,
         aatk=350, arel=2200, rmix=45),
    prog("Air Organ", ("Air", "Pipe", "Breath", "Fifths"), path="Sweep Y", psize=70, prate=0.11, noise=140, aatk=200,
         arel=1500, rmix=40),
    # ---- keys ----
    prog("Tine Dream", ("Tine", "Vibes", "Pure", "Choir Oo"), mx=12, my=88, path="Off", psize=0, velbright=60, chorus=40,
         chrate=0.9, rmix=18, arel=450, wheel="Morph X", wheelamt=80),
    prog("Hammer And Air", ("Hammer", "Strings", "Pluck", "Breath"), mx=10, my=90, path="Off", psize=0, mdec=3000, envx=35,
         velbright=50, rmix=25, arel=600),
    prog("Nylon Halo", ("Nylon", "Glass", "Pluck", "Choir Oo"), mx=8, my=92, path="Off", psize=0, matk=1200, msus=100,
         envx=70, arel=1500, rmix=35),
    prog("Crystal Keys", ("Glass", "Tine", "Chime", "Vibes"), path="Circle", ptrig="Note", prate=1.5, psize=45, dmix=25,
         dtime="1/8 D", rmix=30, arel=900),
    prog("Pipe Loft", ("Pipe", "Organ", "Fifths", "Sub"), mx=35, my=80, path="Off", psize=0, rmix=45, rsize=75, spread=40,
         arel=300, chorus=10),
    prog("Drawbar Spin", ("Organ", "Fifths", "Square", "Reed"), path="Circle", psync="1 Bar", psize=50, chorus=60,
         chrate=5.5, chdepth=30, drive=25, rmix=12, arel=120),
    # ---- bells and mallets ----
    prog("Bell Bloom", ("Bell", "Glass", "Chime", "Shimmer"), mx=0, my=100, path="Off", psize=0, matk=1500, msus=100,
         envx=100, arel=3000, rmix=40),
    prog("Mallet Garden", ("Mallet", "Vibes", "Chime", "Tine"), path="Steps", psync="1/8", psize=90, dmix=25, dtime="1/8 D",
         rmix=25, arel=700),
    prog("Gong Ritual", ("Gong", "Bell", "Metal Pad", "Air"), mx=15, my=85, path="Diagonal", ptrig="Once", prate=0.06,
         psize=60, time=1.5, arel=6000, rmix=55, rsize=90),
    prog("Stretch Bells", ("Chime", "Bell", "Vibes", "Glass"), stretch=45, path="Eight", prate=0.3, psize=50, rmix=40,
         arel=2500),
    prog("Breath Of Bells", ("Breath", "Bell", "Air", "Chime"), mx=85, my=85, path="Off", psize=0, matk=900, mdec=4000,
         msus=0, envx=-70, envy=-30, arel=2500, rmix=45, noise=120),
    # ---- voices and winds ----
    prog("Vox Machine", ("Vox Sweep", "Choir Ee", "Saw", "Hollow"), path="Corners", psync="1/2", psize=100, vowel=50,
         vowelmix=40, aatk=20, arel=400, rmix=22, dmix=15),
    prog("Odd Voices", ("Choir Ee", "Reed", "Choir Ah", "Flute"), oddeven=-60, vowel=70, vowelmix=30, path="Sweep X",
         prate=0.2, psize=70, aatk=90, arel=700, rmix=30),
    prog("Flute Breath", ("Flute", "Breath", "Pipe", "Choir Oo"), mx=15, my=85, path="Off", psize=0, touch="Morph X",
         touchamt=60, aatk=40, arel=350, rmix=30, noise=130, vibrato=12, lfodelay=500),
    prog("Reed Lead", ("Reed", "Flute", "Brass", "Saw"), mx=20, my=80, path="Off", psize=0, voices="Legato", glide=70,
         vibrato=25, lfodelay=400, touch="Bright", touchamt=50, rmix=20, dmix=18, arel=200, spread=25),
    prog("Brass Rise", ("Brass", "Saw", "Reed", "Organ"), mx=10, my=90, path="Off", psize=0, cutoff=70, fenv=40, mdec=500,
         aatk=30, arel=350, chorus=15, rmix=22, velbright=60),
    # ---- bass and lead ----
    prog("Deep Sub", ("Sub", "Saw", "Square", "Pure"), mx=20, my=80, path="Off", psize=0, cutoff=45, fenv=45, mdec=250,
         peak=25, voices="Mono", glide=40, rmix=0, chorus=0, spread=0, drift=5, arel=120),
    prog("Acid Morph", ("Saw", "Square", "Pulse", "Reed"), cutoff=32, peak=70, fenv=60, mdec=180, voices="Legato", glide=60,
         path="Sweep X", psync="1/4", psize=60, drive=35, rmix=5, dmix=15, chorus=0, spread=10, arel=100),
    prog("Wide Saws", ("Saw", "Metal Pad", "Saw", "Pulse"), tuneC=-12, mx=15, my=85, path="Off", psize=0, drift=100,
         spread=100, chorus=60, cutoff=78, arel=600, rmix=20),
    # ---- rhythm ----
    prog("Step Shards", ("Pluck", "Bell", "Square", "Air"), path="Steps", psync="1/16", psize=100, aatk=2, arel=200,
         dmix=30, dtime="1/8 D", rmix=18),
    prog("Pulse Engine", ("Pulse", "Saw", "Square", "Hollow"), path="Circle", psync="1/4", psize=80, cutoff=55, peak=30,
         dmix=20, rmix=15, arel=250, chorus=15),
    # ---- a clean start ----
    prog("Clean Slate", ("Pure", "Saw", "Square", "Sub"), path="Off", psize=0, mx=0, my=100, chorus=0, rmix=0, drift=0,
         spread=0, arel=200),
]


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        for line in (root / "build/levels.txt").read_text().splitlines():
            parts = line.split("\t")
            if len(parts) < 3 or parts[0] != "LEVEL":
                continue
            name, rms = parts[1], float(parts[2])
            now = levels.get(name, panel.params[0][2])
            levels[name] = round(max(-30.0, min(3.0, now + TARGET_DB - rms)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "mz_params.h"', "namespace mz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[40]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            _, _, _, lo, hi, _, _, _, _ = panel.params[panel.ID[k]]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 40 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x)
                          for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/mz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
