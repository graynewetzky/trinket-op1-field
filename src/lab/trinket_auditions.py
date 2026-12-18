#!/usr/bin/env python3
"""TRINKET's phase 1 auditions, rendered on the computer through the engine as compiled for the unit.

    python3 -I examples/trinket/lab/trinket_auditions.py --bin <folder of trinket_render, trinket_mix>
        --bank <bank folder> --vcsl <VCSL folder> --out <audition folder>

Writes the audition folder and its README.md (what each file is, what to listen for). Nothing here proves anything
about the OP-1 Field. Everything heard is TRINKET's library (VCSL, CC0) or, in the grooves only, a backing of VCSL's
own drum kit and upright piano (CC0), sequenced here: original patterns, no sampled music.
"""

import argparse
import importlib.util
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("trinket_library", os.path.join(HERE, "..", "tools", "trinket_library.py"))
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

CATS = lib.CATEGORIES
NOTE = lib.KEY_NAMES
GAIN_DB = 6.0          # every non-groove audition: one fixed gain (their levels against each other are the engine's)


def keymap(cat):
    out = []
    for k, a in enumerate(lib.LIB[cat]["keys"]):
        if a is None:
            continue
        kind = "gesture" if a.get("steps") else "held" if a.get("held") else "reverse" if a.get("reverse") else "strike"
        long_ = kind != "strike" or (a.get("most", 0) >= 1.0) or (a.get("like") and lib_long(cat, a["like"]))
        out.append(dict(key=k, name=a["name"], kind=kind, long=bool(long_)))
    return out


def lib_long(cat, name):
    for a in lib.LIB[cat]["keys"]:
        if a and a["name"] == name:
            return a.get("most", 0) >= 1.0 or a.get("held")
    return False


def slug(s):
    return "".join(c if c.isalnum() else "_" for c in s).strip("_").lower()


class Ctx:
    def __init__(self, a):
        self.a = a
        self.lines = []           # README lines

    def render(self, score, path, gain=GAIN_DB):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        sp = path[:-4] + ".score"
        open(sp, "w").write(score)
        r = subprocess.run([os.path.join(self.a.bin, "trinket_render"), self.a.bank, sp, path, str(gain)],
                           capture_output=True, text=True, check=True)
        os.remove(sp)
        return r.stdout.strip()


def head(cat, **kv):
    base = dict(category=cat, mode="locked", stretch=100, pitch=50, damp=0, age=0, attack=50, dynamics=50, space=0,
                tempo=90, pan=16, reverse=0)
    base.update(kv)
    return "set " + " ".join("%s=%s" % (k, v) for k, v in base.items()) + "\n"


# ---------------------------------------------------------------- 1. every articulation, on its own

def articulations(c):
    for ci, cat in enumerate(CATS):
        for m in keymap(cat):
            s = head(cat)
            k = m["key"]
            if m["kind"] == "strike":
                gap = 1.8 if m["long"] else 0.75
                s += "".join("%.2f %d %d 0.3\n" % (0.1 + i * gap, k, v) for i, v in enumerate((50, 85, 120)))
                tail = 2.0 if m["long"] else 0.8
            elif m["kind"] == "held":
                s += "0.1 %d 110 2.2\n%.2f %d 110 0.5\n" % (k, 3.0, k)
                tail = 1.2
            elif m["kind"] == "reverse":
                s += "0.1 %d 110 3.0\n%.2f %d 70 3.0\n" % (k, 3.4, k)
                tail = 0.5
            else:
                s += "0.1 %d 110 0.5\n2.1 %d 75 0.5\n" % (k, k)
                tail = 2.0
            s = "tail %.1f\n" % tail + s
            path = os.path.join(c.a.out, "01_articulations", "%d_%s" % (ci + 1, cat.lower()),
                                "%02d_%s_%s.wav" % (k + 1, NOTE[k].replace("#", "s") + ("" if k < 12 else "2"), slug(m["name"])))
            c.render(s, path)
    c.lines += ["## 1. Every articulation on its own: `01_articulations/<category>/`", "",
                "One file per key, named by key number (1-24, left to right), note and articulation. Strikes play three times "
                "(velocity 50, 85, 120: listen to the velocity layers change the tone, not only the level). Rolls and sweeps "
                "(held) play held for 2.2 s, then held 0.5 s (letting go ends them in 60 ms). Reversed ones play at 110 and 70. "
                "Gestures play twice at 90 BPM (110, then 75). All settings at their defaults: LOCKED, DAMP 0, AGE 0, "
                "ATTACK 50, DYNAMICS 50, SPACE 0, PITCH 50.", ""]


# ---------------------------------------------------------------- 2. one file per category: every key in order

def categories(c):
    c.lines += ["## 2. Each category, every key in order: `02_categories/`", "",
                "Keys 1-24 left to right at velocity 105, LOCKED, defaults. The times below are where each key starts.", ""]
    for ci, cat in enumerate(CATS):
        s = head(cat)
        t = 0.2
        cue = []
        for m in keymap(cat):
            ln = 1.2 if m["kind"] == "held" else 0.3
            s += "%.2f %d 105 %.1f\n" % (t, m["key"], ln)
            cue.append("%d %s %s (%.1f s)" % (m["key"] + 1, NOTE[m["key"]], m["name"], t))
            t += 2.2 if m["long"] else 0.8
        s = "tail 2.0\n" + s
        path = os.path.join(c.a.out, "02_categories", "%d_%s.wav" % (ci + 1, cat.lower()))
        c.render(s, path)
        c.lines += ["- **%s** (`%s`): %s" % (cat, os.path.basename(path), "; ".join(cue)), ""]


# ---------------------------------------------------------------- 3. all eight, a phrase each

PHRASES = {     # 16 steps of a bar of sixteenths: (step, key, velocity); two bars each, at 90 BPM
    "CHIME": [(0, 12, 100), (24, 19, 95)],
    "BLOCK": [(0, 0, 110), (3, 2, 80), (6, 0, 90), (10, 2, 95), (12, 4, 100), (14, 1, 60), (16, 0, 110), (19, 2, 80),
              (22, 7, 100), (26, 9, 90), (28, 19, 105)],
    "BELL": [(0, 0, 110), (3, 1, 80), (6, 0, 95), (8, 7, 100), (10, 9, 90), (12, 1, 85), (16, 0, 110), (19, 1, 80),
             (22, 0, 95), (24, 19, 100), (28, 6, 100)],
    "SHAKE": [(i, (2 if i % 2 == 0 else 5), (105 if i % 4 == 0 else 70 if i % 2 else 85)) for i in range(28)] + [(28, 20, 100)],
    "SCRAPE": [(0, 2, 100), (6, 0, 85), (8, 1, 80), (12, 0, 90), (16, 3, 100), (22, 0, 85), (24, 19, 100)],
    "JINGLE": [(4, 0, 105), (12, 0, 105), (14, 1, 60), (20, 0, 105), (26, 7, 85), (28, 0, 110)],
    "SKIN": [(0, 1, 90), (6, 0, 105), (8, 6, 80), (10, 0, 100), (12, 8, 70), (14, 4, 105), (16, 1, 90), (22, 0, 105),
             (24, 19, 100)],
    "JUNK": [(0, 11, 110), (4, 10, 105), (7, 9, 80), (10, 11, 95), (12, 10, 105), (15, 5, 85), (16, 11, 110),
             (20, 10, 105), (24, 20, 100), (28, 21, 100)],
}
SIX = 60.0 / 90 / 4     # a sixteenth at 90 BPM


def held_keys(cat):
    return {m["key"] for m in keymap(cat) if m["kind"] == "held"}


def phrase(cat, t0=0.0, **kv):
    s = head(cat, **kv)
    held = held_keys(cat)
    for st, k, v in PHRASES[cat]:
        s += "%.3f %d %d %.2f\n" % (t0 + 0.1 + st * SIX, k, v, 0.9 if k in held else 0.15)
    return s


def all_categories(c):
    parts = []
    t = 0.0
    for cat in CATS:
        parts.append((cat, t))
        t += 32 * SIX + 1.2
    # one category in memory at a time: each phrase is its own render, then they are joined
    tmp = []
    for cat, t0 in parts:
        p = os.path.join(c.a.out, "_tmp_%s.wav" % cat)
        c.render("tail 1.0\n" + phrase(cat, t0), p)
        tmp.append(p)
    out = os.path.join(c.a.out, "03_all_categories.wav")
    subprocess.run([os.path.join(c.a.bin, "trinket_mix"), out, "-19"] + ["part:%s:0" % p for p in tmp],
                   check=True, capture_output=True)
    for p in tmp:
        os.remove(p)
    c.lines += ["## 3. All eight categories: `03_all_categories.wav`", "",
                "A two-bar phrase of each at 90 BPM, LOCKED, defaults: " + ", ".join(
                    "%s at %.1f s" % (cat, t0) for cat, t0 in parts) + ". Brought to -19 LUFS as a whole.", ""]


# ---------------------------------------------------------------- 4. dry against aged

def dry_aged(c):
    ages = (0, 35, 70, 100)
    for ci, cat in enumerate(CATS):
        s = "tail 1.2\n"
        for i, a in enumerate(ages):
            s += phrase(cat, i * (32 * SIX + 0.8), age=a)
        c.render(s, os.path.join(c.a.out, "04_dry_vs_aged", "%d_%s.wav" % (ci + 1, cat.lower())))
    c.lines += ["## 4. Dry against aged: `04_dry_vs_aged/`", "",
                "The same two-bar phrase four times: AGE 0 (the recording), 35, 70, 100, each starting %.1f s after the "
                "last. AGE adds warm saturation, a narrower band, a low cut, a mid colour, softer transients and a slow "
                "pitch wobble; no noise (DUST does that). Its level is made up per category, so it is not a volume knob."
                % (32 * SIX + 0.8), ""]


# ---------------------------------------------------------------- 5. gestures

def gestures(c):
    c.lines += ["## 5. Gestures, rolls and sweeps: `05_gestures/`", "",
                "Per category, every gesture (several strikes in time, tempo-synced at 90 BPM; flams in milliseconds), "
                "every held roll or sweep (held 2 s) and every reversed sound, in key order, each 3 s apart. Then the "
                "same gestures in HUMAN.", ""]
    for ci, cat in enumerate(CATS):
        ms = [m for m in keymap(cat) if m["kind"] != "strike"]
        s = "tail 2.5\n" + head(cat)
        t = 0.2
        cue = []
        for m in ms:
            s += "%.2f %d 105 %.1f\n" % (t, m["key"], 2.0 if m["kind"] == "held" else 0.3)
            cue.append("%s %.0f s" % (m["name"], t))
            t += 3.0
        s += head(cat, mode="human")
        for m in ms:
            if m["kind"] == "gesture":
                s += "%.2f %d 105 0.3\n" % (t, m["key"])
                t += 2.2
        c.render(s, os.path.join(c.a.out, "05_gestures", "%d_%s.wav" % (ci + 1, cat.lower())))
        c.lines += ["- **%s**: %s" % (cat, ", ".join(cue)), ""]


# ---------------------------------------------------------------- 6. LOCKED against HUMAN

def locked_human(c):
    demos = [
        ("tambourine_16ths", "JINGLE", [(i, 0 if i % 4 == 2 else 1, 100 if i % 4 == 2 else 75) for i in range(64)]),
        ("shaker_16ths", "SHAKE", [(i, 2 if i % 2 == 0 else 5, 100 if i % 4 == 0 else 80) for i in range(64)]),
        ("woodblock_8ths", "BLOCK", [(i, 0, 100 if i % 8 == 0 else 85) for i in range(0, 64, 2)]),
        ("conga_pattern", "SKIN", [(s + 16 * b, k, v) for b in range(4) for (s, k, v) in
                                   ((0, 1, 90), (6, 0, 105), (8, 1, 85), (10, 0, 100), (14, 4, 105))]),
    ]
    for name, cat, pat in demos:
        s = "tail 1.5\n"
        for half, kv in enumerate(({"mode": "locked"}, {"mode": "human", "variation": 45})):
            s += head(cat, **kv)
            t0 = half * (64 * SIX + 1.0)
            for st, k, v in pat:
                s += "%.3f %d %d 0.12\n" % (t0 + 0.1 + st * SIX, k, v)
        c.render(s, os.path.join(c.a.out, "06_locked_vs_human", name + ".wav"))
    c.lines += ["## 6. LOCKED against HUMAN: `06_locked_vs_human/`", "",
                "Four bars LOCKED, then the same four bars (same keys, same velocities) in HUMAN at VARIATION 45. LOCKED "
                "repeats one take exactly every time (reproducible on tape; VARIATION picks which take). HUMAN draws a "
                "different take each hit (never the same twice running), blurs the velocity layer's edge, and moves each "
                "hit a little in pitch (up to +-9 cents here), level (+-0.6 dB) and time (up to 3 ms late; a gesture's later "
                "steps +-2 ms).",
                "Files: tambourine 16ths, shaker 16ths, woodblock 8ths, a conga pattern.", ""]


# ---------------------------------------------------------------- 7. grooves

PIANO = {45: "A2", 47: "B2", 49: "C#3", 51: "D#3", 53: "F3", 55: "G3", 57: "A3", 59: "B3", 61: "C#4", 63: "D#4",
         65: "F4", 67: "G4", 69: "A4"}


def piano_file(vcsl, m):
    s = min(PIANO, key=lambda k: abs(k - m))
    return (os.path.join(vcsl, "Chordophones/Zithers/Upright Piano, Knight/Sustains/Player_vl1_rr1_%s.wav" % PIANO[s]),
            2 ** ((m - s) / 12.0))


def kit(vcsl):
    B = os.path.join(vcsl, "Membranophones/Struck Membranophones/")
    H = os.path.join(vcsl, "Idiophones/Struck Idiophones/Hi-Hat Cymbal/")
    return {
        "K": [B + "Bass Drum 1/BDrumNew_hit_v7_rr1_Sum.wav", B + "Bass Drum 1/BDrumNew_hit_v5_rr1_Sum.wav"],
        "S": [B + "Snare Drum, Rope Tension/Hi/RopeSnare_hi_sn_Main_vl3_rr1.wav",
              B + "Snare Drum, Rope Tension/Hi/RopeSnare_hi_sn_Main_vl3_rr3.wav"],
        "g": [B + "Snare Drum, Rope Tension/Hi/RopeSnare_hi_sn_Main_vl1_rr1.wav"],
        "h": [H + "HiHat_HitC_v2_rr1_Mid.wav", H + "HiHat_HitC_v2_rr2_Mid.wav", H + "HiHat_HitC_v3_rr1_Mid.wav"],
        "o": [H + "HiHat_HitO_rr1_Mid.wav"],
    }


GROOVES = [
    dict(name="1_dust_soul", title="DUST SOUL", bpm=90, swing=0.56, bars=8,
         drums={"K": [0, 3, 8, 10], "S": [4, 12], "g": [7, 15], "h": [0, 2, 4, 6, 8, 10, 12, 14]},
         chords=[[50, 57, 60, 64, 65], [46, 53, 57, 62, 65], [43, 55, 58, 62, 65], [45, 55, 61, 64, 67]],
         parts=[
             ("JINGLE", dict(mode="human", variation=35, age=40, space=20, pan=20), -9,
              [(b * 16 + s, k, v) for b in range(8) for (s, k, v) in ((4, 0, 100), (12, 0, 100), (11, 1, 55))]
              + [(7 * 16 + 12, 20, 100)]),
             ("SHAKE", dict(mode="human", variation=40, age=40, space=15, pan=11), -12,
              [(b * 16 + s, 2 if s % 2 == 0 else 5, 95 if s % 4 == 0 else 72) for b in range(2, 8) for s in range(16)]),
             ("CHIME", dict(age=30, space=35), -10, [(3 * 16 + 10, 12, 95), (7 * 16 + 12, 20, 90)]),
         ],
         note="Dusty soul loop: tambourine under the snare (with a muted ghost), shaker 16ths from bar 3 in HUMAN, a "
              "chime sweep leading into bar 5 and a rising cascade into the loop's end."),
    dict(name="2_stone", title="STONE", bpm=84, swing=0.5, bars=8,
         drums={"K": [0, 7, 10], "S": [4, 12], "h": [2, 6, 10, 14]},
         chords=[[49, 56, 61, 64], [49, 56, 61, 64], [45, 52, 57, 61], [47, 54, 59, 62]],
         parts=[
             ("BELL", dict(mode="human", variation=25, age=65, damp=20, space=25, pan=21), -12,
              [(b * 16 + s, k, v) for b in range(8) for (s, k, v) in ((3, 1, 80), (11, 1, 70))] + [(3 * 16 + 14, 22, 95)]),
             ("BLOCK", dict(age=60, damp=15, space=20, pan=12), -11,
              [(b * 16 + s, k, v) for b in range(8) for (s, k, v) in ((6, 2, 95), (14, 2, 75))] + [(7 * 16 + 12, 19, 100)]),
             ("SCRAPE", dict(mode="human", variation=30, age=55, space=30, pan=18), -12,
              [(b * 16 + 8, 0, 85) for b in range(0, 8, 2)] + [(3 * 16 + 12, 2, 95), (7 * 16 + 12, 7, 100)]),
         ],
         note="Sparse and dark, AGE 55-65: a muted cowbell on the off-sixteenths, a low woodblock answering, a guiro "
              "every other bar, a cowbell choke at bar 4 and a vibraslap into the loop's end."),
    dict(name="3_blue_note", title="BLUE NOTE", bpm=92, swing=0.6, bars=8,
         drums={"K": [0, 10], "S": [4, 12], "g": [9, 14], "h": [0, 4, 6, 8, 12, 14], "o": [10]},
         chords=[[50, 60, 64, 65, 69], [43, 53, 57, 59, 64], [48, 55, 59, 62, 64], [45, 55, 60, 61, 64]],
         parts=[
             ("SKIN", dict(mode="human", variation=45, age=35, space=25, pan=10), -9,
              [(b * 16 + s, k, v) for b in range(8) for (s, k, v) in
               ((0, 1, 85), (6, 0, 100), (8, 1, 80), (10, 0, 95), (14, 4, 105))] + [(7 * 16 + 8, 19, 100)]),
             ("BLOCK", dict(age=35, space=25, pan=22), -14,
              [(b * 16 + s, 4, 95) for b in range(0, 8, 2) for s in (0, 6, 12)] +
              [(b * 16 + s, 4, 90) for b in range(1, 8, 2) for s in (4, 8)]),
             ("JINGLE", dict(mode="human", variation=35, age=35, space=20, pan=19), -14,
              [(b * 16 + 12, 2, 95) for b in range(8)]),
         ],
         note="Jazz-leaning, swung: a HUMAN conga tumbao, claves in a 3-2 clave, an open tambourine on 4, the conga "
              "flourish into the loop's end."),
    dict(name="4_scrapyard", title="SCRAPYARD", bpm=88, swing=0.54, bars=8,
         drums={"K": [0, 6, 10], "S": [4, 12], "h": [0, 2, 4, 6, 8, 10, 12, 14]},
         chords=[[47, 54, 57, 62], [47, 54, 57, 62], [43, 50, 55, 59], [45, 52, 57, 60]],
         parts=[
             ("JUNK", dict(mode="human", variation=40, age=70, space=20, pan=14), -10,
              [(b * 16 + s, k, v) for b in range(8) for (s, k, v) in
               ((3, 11, 85), (4, 10, 90), (9, 9, 70), (12, 10, 95), (14, 5, 75))] + [(3 * 16 + 14, 20, 100), (7 * 16 + 12, 19, 100)]),
             ("SCRAPE", dict(age=60, space=25, pan=20), -13,
              [(b * 16 + 8, 9, 85) for b in range(1, 8, 2)] + [(7 * 16 + 8, 10, 95)]),
         ],
         note="Found objects, AGE 70: a crate knocked as a kick and slapped under the snare, anvil taps, a pipe, a "
              "ratchet every other bar and a run of it into the end; anvil double at bar 4, crate double at bar 8."),
]


def groove(c, g, folder=None):
    six = 60.0 / g["bpm"] / 4
    swing = lambda st: st * six + ((g["swing"] - 0.5) * 2 * six if st % 2 else 0.0)
    bar = 16
    folder = folder or os.path.join(c.a.out, "07_grooves")
    os.makedirs(folder, exist_ok=True)
    tmp = []
    for cat, kv, gdb, pat in g["parts"]:
        s = "tail 2.0\n" + head(cat, tempo=g["bpm"], **kv)
        held = held_keys(cat)
        for st, k, v in pat:
            s += "%.4f %d %d %.2f\n" % (0.05 + swing(st % bar) + (st // bar) * bar * six, k, v, 1.0 if k in held else 0.12)
        p = os.path.join(folder, "_tmp_%s.wav" % cat)
        c.render(s, p, gain=0)
        tmp.append("part:%s:%.1f" % (p, gdb))
    ev = []
    K = kit(c.a.vcsl)
    for b in range(g["bars"]):
        t0 = 0.05 + b * bar * six
        for d, steps in g["drums"].items():
            for i, st in enumerate(steps):
                if d == "g" and b % 2 == 0 and st != steps[-1]:
                    continue
                f = K[d][(b + i) % len(K[d])]
                gain = {"K": -2, "S": -4, "g": -16, "h": -17 if st % 4 else -14, "o": -18}[d]
                ln = {"K": 0.45, "S": 0.3, "g": 0.2, "h": 0.12, "o": 0.4}[d]
                lp = {"K": 2500, "S": 7000, "g": 6000, "h": 9000, "o": 8000}[d]
                pan = {"K": 0, "S": 0, "g": 0.05, "h": -0.25, "o": -0.25}[d]
                ev.append('%.4f "%s" %.1f 1.0 %.2f %.2f %d' % (t0 + swing(st), f, gain, pan, ln, lp))
        ch = g["chords"][(b // 2) % len(g["chords"])]
        if b % 2 == 0:
            for j, m in enumerate(ch):
                f, sp = piano_file(c.a.vcsl, m)
                ev.append('%.4f "%s" %.1f %.5f %.2f %.2f %d' % (t0 + 0.012 * j, f, -12, sp, -0.3 + 0.6 * j / max(1, len(ch) - 1),
                                                                 2 * bar * six - 0.1, 3200))
    evf = os.path.join(folder, "_tmp_events.txt")
    open(evf, "w").write("\n".join(ev) + "\n")
    out = os.path.join(folder, g["name"] + ".wav")
    r = subprocess.run([os.path.join(c.a.bin, "trinket_mix"), out, "-14"] + tmp + ["events:" + evf],
                       check=True, capture_output=True, text=True)
    for t in tmp:
        os.remove(t.split(":")[1])
    os.remove(evf)
    return r.stdout.strip()


def grooves(c):
    c.lines += ["## 7. Grooves: `07_grooves/`", "",
                "Original eight-bar boom bap loops. The drums and piano are a backing for context only, made from VCSL's own "
                "drum kit (concert bass drum, rope-tension snare, hi-hat) and upright piano (CC0), sequenced here; they are "
                "not part of TRINKET. Each TRINKET category is its own pass (as each would be its own tape track), sitting "
                "under the drums. Each loop brought to -14 LUFS.", ""]
    for g in GROOVES:
        groove(c, g)
        c.lines += ["- **%s** (`%s.wav`, %d BPM): %s Settings: %s." % (
            g["title"], g["name"], g["bpm"], g["note"],
            "; ".join("%s %s" % (cat, ", ".join("%s %s" % kv for kv in sorted(kv.items()))) for cat, kv, _, _ in g["parts"])), ""]


# ---------------------------------------------------------------- phase 2: the revised AGE

def age_revised(c):
    """Per category, the same two-bar phrase at AGE 0, 25, 50, 75 and 100, each brought to AGE 0's loudness; and one
    groove three times (AGE 0, 50, 85)."""
    folder = os.path.join(c.a.out, "age")
    os.makedirs(folder, exist_ok=True)
    mix = os.path.join(c.a.bin, "trinket_mix")
    for ci, cat in enumerate(CATS):
        parts = []
        for age in (0, 25, 50, 75, 100):
            p = os.path.join(folder, "_tmp_%s_%d.wav" % (cat, age))
            c.render("tail 0.8\n" + phrase(cat, age=age), p)
            parts.append(p)
        subprocess.run([mix, "match", os.path.join(folder, "%d_%s.wav" % (ci + 1, cat.lower())), "0.6"] + parts,
                       check=True, capture_output=True)
        for p in parts:
            os.remove(p)
    seg = 32 * SIX + 0.6
    c.lines += ["# TRINKET phase 2: the revised AGE", "",
                "Rendered on a computer through the engine as compiled for the unit. **Not played on an OP-1 Field.**", "",
                "## `age/<n>_<category>.wav`", "",
                "One two-bar phrase per category, five times: AGE 0 (the approved dry sound, unchanged), 25, 50, 75, 100. "
                "Each repeat starts %.1f s after the last and is brought to AGE 0's loudness, so what you hear is the "
                "character, not the level. Everything else at its default (LOCKED, DAMP 0, SPACE 0)." % seg, "",
                "What AGE does now, in order: a compressor (block rate, fast attack, 60 ms release), its makeup driving a "
                "saturation curve (with a little even harmonic), a sample-and-hold at a lower rate with no filter before "
                "it (the old samplers' aliasing grit: about 36 kHz at 25, 22 kHz at 50, 15 kHz at 75, 9.5-13 kHz at 100), "
                "fewer bits (about 14 at 25, 12 at 50, 10 at 75, 8-9 at 100), a mid colour, a reconstruction low pass at half "
                "that rate and a low cut. Each category has its own amounts: wood and skins are squeezed and driven "
                "hardest, metal and chimes crushed more than driven, shakers and jingles keep their top. No noise is added.", ""]
    g = dict(GROOVES[0])
    out = []
    for age in (0, 50, 85):
        gg = dict(g)
        gg["name"] = "_tmp_groove_%d" % age
        gg["parts"] = [(cat, dict(kv, age=age), gdb, pat) for cat, kv, gdb, pat in g["parts"]]
        groove(c, gg, folder=folder)
        out.append(os.path.join(folder, gg["name"] + ".wav"))
    subprocess.run([mix, "match", os.path.join(folder, "9_groove_dust_soul_age_0_50_85.wav"), "0.8"] + out,
                   check=True, capture_output=True)
    for p in out:
        os.remove(p)
    c.lines += ["## `age/9_groove_dust_soul_age_0_50_85.wav`", "",
                "DUST SOUL (90 BPM) three times: every TRINKET part (tambourine, shaker, chimes) at AGE 0, then 50, then 85; "
                "the backing (VCSL drums and piano, CC0, for context only) unchanged. Each pass brought to the first's "
                "loudness.", ""]



# ---------------------------------------------------------------- pack 5: STRETCH as varispeed

def stretch_set(c):
    folder = c.a.out
    c.lines += ["# TRINKET pack 5: STRETCH (varispeed)", "",
                "Rendered on a computer through the pack 5 engine (`trinket_core.h`) as it compiles for the unit, with a "
                "stand-in for the drum engine. **Not played on an OP-1 Field.** 44.1 kHz 16-bit stereo, one fixed gain, "
                "LOCKED, 90 BPM, PITCH 0, AGE 0 and SPACE 0. Each passage plays at STRETCH 50 %, 100 %, 150 % and 200 %, "
                "with a pause between. STRETCH changes speed and pitch together, as a tape or record does: 50 % is twice "
                "as fast and an octave up, 150 % seven semitones down, 200 % half as fast and an octave down. 100 % is "
                "pack 4's playback.", ""]

    def four(cat, keys, gap, name, title, note):
        s = "tail 2.0\n"
        t = 0.2
        cue = []
        for st in (50, 100, 150, 200):
            s += head(cat, stretch=st)
            cue.append("%d %% at %.0f s" % (st, t))
            for k in keys:
                s += "%.2f %d 105 0.1\n" % (t, k)
                t += gap * st / 100.0
            t += 1.0
        c.render(s, os.path.join(folder, name))
        names = {m["key"]: m["name"] for m in keymap(cat)}
        c.lines += ["- `%s`: %s (%s). %s. Starts: %s." % (name, title, ", ".join("%d %s" % (k + 1, names.get(k, "?")) for k in keys), note,
                                                 "; ".join(cue)), ""]

    four("CHIME", [12, 14, 16, 18], 3.2, "1_chime_sweeps.wav", "CHIME recorded sweeps and strokes",
         "Recordings read faster or slower")
    four("CHIME", [19, 20, 21, 23], 1.6, "2_chime_cascades.wav", "CHIME generated cascades",
         "The strikes closer or further apart, each read at the same speed")
    four("JINGLE", [13, 14, 15, 16], 2.1, "3_jingle_rolls.wav", "JINGLE recorded rolls", "Recordings read faster or slower")
    four("SCRAPE", [2, 11, 20, 21], 1.5, "4_scrape.wav", "SCRAPE runs and gestures",
         "Two recorded runs, then two generated gestures")
    four("SKIN", [20, 22, 21, 23], 1.3, "5_skin_rolls.wav", "SKIN rolls and gestures",
         "Two recorded bongo rolls, then two generated gestures")
    c.lines += ["Single strikes are not changed by STRETCH (the page says NO STRETCH); PITCH transposes on top of it, "
                "a semitone a detent.", ""]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--bank", required=True)
    ap.add_argument("--vcsl", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--only", choices=("phase1", "age", "stretch"), default="phase1")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    c = Ctx(a)
    if a.only == "stretch":
        stretch_set(c)
        open(os.path.join(a.out, "README.md"), "w").write("\n".join(c.lines) + "\n")
        return
    if a.only == "age":
        age_revised(c)
        open(os.path.join(a.out, "README.md"), "w").write("\n".join(c.lines) + "\n")
        return
    c.lines = ["# TRINKET phase 1 auditions", "",
               "Rendered on a computer through TRINKET's engine (`trinket_core.h`) exactly as it compiles for the unit, "
               "with a stand-in for the drum engine around it. **Not played on an OP-1 Field.** 44.1 kHz 16-bit stereo. "
               "Sections 1, 2, 4, 5 and 6 share one fixed gain (+%.0f dB), so their levels against each other are the "
               "engine's own. Sections 3 and 7 are brought to a loudness as a whole." % GAIN_DB, "",
               "Start with `07_grooves/`, then `02_categories/` for each category's whole keyboard.", ""]
    articulations(c)
    categories(c)
    all_categories(c)
    dry_aged(c)
    gestures(c)
    locked_human(c)
    grooves(c)
    open(os.path.join(a.out, "README.md"), "w").write("\n".join(c.lines) + "\n")


if __name__ == "__main__":
    main()
