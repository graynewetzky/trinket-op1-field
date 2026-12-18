#!/usr/bin/env python3
"""TRINKET's constant tables (trinket_tables.h): DAMP per category, ATTACK, DYNAMICS, AGE, SPACE, pitch.

    python3 -I examples/trinket/tools/trinket_tables.py [--no-makeup]

AGE's makeup per category comes from tools/makeup.json, measured with none applied:
    trinket_tables.py --no-makeup; build lab/trinket_render; trinket_render <banks> agecal tools/makeup.json;
    trinket_tables.py

Knot tables have 21 knots (value 0, 5, ..., 100), read with linear interpolation by tk_at (trinket_core.h).
The engine runs at 88,200 frames a second in blocks of 128 (1.451 ms).
"""

import json
import math
import os
import sys

RATE = 88200.0
BLOCK = 128
BLOCK_S = BLOCK / RATE
KNOTS = [5 * i for i in range(21)]
OUT = os.path.join(os.path.dirname(__file__), "..", "trinket_tables.h")

# DAMP, per category: at value d (1..100) the note holds for `hold` ms, then falls to -60 dB in `t60` s, both moving
# geometrically from their value at 1 to their value at 100; the voice's low pass closes from open to `lp` Hz.
# At 0 nothing is damped. Wood and skin stop fast and darken (a hand on the head); metal rings and is choked;
# shakers and scrapes have no ring to damp, so DAMP only tightens their tail.
DAMP = [  # category   t60 at 1, at 100   hold at 1, at 100 (ms)   low pass at 100 (Hz; 0 none)
    ("CHIME",  4.0, 0.12, 300, 15, 6000),
    ("BLOCK",  0.8, 0.035, 40, 4, 5000),
    ("BELL",   2.0, 0.06, 60, 6, 3000),
    ("SHAKE",  1.0, 0.05, 120, 10, 0),
    ("SCRAPE", 2.0, 0.08, 200, 20, 0),
    ("JINGLE", 1.5, 0.06, 60, 8, 8000),
    ("SKIN",   0.9, 0.04, 40, 6, 1500),
    ("JUNK",   2.0, 0.05, 50, 5, 3000),
]


# AGE at 100, per category. drive: dB into the saturation (beyond the compressor's own makeup); ratio: the compressor's; rate: the sample and hold's (Hz);
# bits: the resolution left; bright: the reconstruction's low pass against half the rate; low_cut: Hz of the high pass;
# wobble: cents. Wood and skin are driven and squeezed hardest (they thicken); metal and chimes are crushed in rate and
# bits more than driven (they grit, and a driven ring only buzzes); shakers and jingles keep their top (their grain is
# in it) and are crushed hardest in resolution; hand drums keep their low end.
AGE_PROFILE = {
    "CHIME":  dict(drive=6,  ratio=2.5, rate=12000, bits=8, bright=1.3, low_cut=220, wobble=14),
    "BLOCK":  dict(drive=14, ratio=4.5, rate=11000, bits=9, bright=1.0, low_cut=110, wobble=4),
    "BELL":   dict(drive=16, ratio=4.5, rate=10000, bits=8, bright=1.1, low_cut=150, wobble=10),
    "SHAKE":  dict(drive=8,  ratio=3.0, rate=13000, bits=8, bright=1.3, low_cut=260, wobble=0),
    "SCRAPE": dict(drive=10, ratio=3.0, rate=11000, bits=9, bright=1.2, low_cut=160, wobble=4),
    "JINGLE": dict(drive=10, ratio=3.5, rate=13000, bits=8, bright=1.3, low_cut=220, wobble=4),
    "SKIN":   dict(drive=16, ratio=6.0, rate=10000, bits=9, bright=1.0, low_cut=35,  wobble=3),
    "JUNK":   dict(drive=14, ratio=4.0, rate=9500,  bits=8, bright=1.1, low_cut=90,  wobble=8),
}


def geo(a, b, t):
    return a * (b / a) ** t


def one_pole(hz):
    """Q15 coefficient of y += a (x - y) for a cutoff of hz; 32767 is 'open' (the caller skips the pole)."""
    if hz <= 0 or hz >= 20000:
        return 32767
    return min(32766, int(round(32768 * (1 - math.exp(-2 * math.pi * hz / RATE)))))


def fmt(name, vals, ctype="int", per=12):
    lines = []
    for i in range(0, len(vals), per):
        lines.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    return "static const %s %s[%d] = {\n%s\n};" % (ctype, name, len(vals), "\n".join(lines))


def main():
    L = ["// TRINKET's constant tables, written by tools/trinket_tables.py: do not edit by hand.",
         "// Knot tables: 21 knots, the value 0, 5, ..., 100. The engine: 88,200 frames a second, blocks of 128.",
         "",
         "#ifndef TRINKET_TABLES_H",
         "#define TRINKET_TABLES_H",
         ""]

    # DAMP: the per-block multiplier (Q16) after the hold, the hold (blocks), the low pass (Q15), and how many blocks
    # the note lasts before it is 40 dB down (a reversed note starts that far from its end)
    mul, hold, lp, life = [], [], [], []
    for (_, t60a, t60b, ha, hb, lphz) in DAMP:
        for v in KNOTS:
            if v == 0:
                mul.append(65536); hold.append(65535); lp.append(32767); life.append(65535)
                continue
            t = (v - 1) / 99.0
            t60 = geo(t60a, t60b, t)
            h = geo(ha, hb, t) / 1000.0
            m = 10 ** (-3.0 / (t60 / BLOCK_S))                # -60 dB over t60
            mul.append(min(65535, int(round(65536 * m))))
            hold.append(int(round(h / BLOCK_S)))
            if lphz:
                hz = geo(20000.0, float(lphz), t ** 0.7)
                lp.append(one_pole(hz) if hz < 19000 else 32767)
            else:
                lp.append(32767)
            life.append(int(round((h + t60 * 40 / 60) / BLOCK_S)))
    L.append("// DAMP, eight categories of 21 knots: the multiplier a block after the hold (Q16; 65,536: none), the hold")
    L.append("// (blocks; 65,535: none), the voice's low pass (Q15; 32,767: open) and the blocks to fall 40 dB.")
    L.append(fmt("TK_DAMP_MUL", mul, per=21))
    L.append(fmt("TK_DAMP_HOLD", hold, per=21))
    L.append(fmt("TK_DAMP_LP", lp, per=21))
    L.append(fmt("TK_DAMP_LIFE", life, per=21))

    # ATTACK: below 50 a fade in (frames) of 30 ms x ((50 - v) / 50)^2; above, a boost of the first 12 ms of up to
    # +6 dB (Q12 added at the start, falling to none over TK_BOOST_BLOCKS)
    def rise(frames):                 # the fade in's rise a block (Q16); 65,536 or more: none (the attack as recorded)
        return 65536 if frames < 64 else int(round(65536.0 * BLOCK / frames))
    fade = []
    boost = []
    for v in KNOTS:
        fade.append(rise(0.030 * RATE * ((50 - v) / 50.0) ** 2) if v < 50 else 65536)
        boost.append(int(round(4096 * (v - 50) / 50.0)) if v > 50 else 0)
    L.append("// ATTACK: the fade in's rise a block (Q16; 65,536: none, from 50 up) and the boost at the start (Q12 added")
    L.append("// to 1, from 50 up).")
    L.append(fmt("TK_ATTACK_RISE", fade, per=21))
    L.append(fmt("TK_ATTACK_BOOST", boost, per=21))
    L.append("enum { TK_BOOST_BLOCKS = 8 };")

    # velocity: how far under full a velocity plays (0..1, Q12), shaped (1 - (v/127)^0.6); 33 knots, velocity / 4
    vel = [int(round(4096 * (1 - (min(127, 4 * i) / 127.0) ** 0.6))) for i in range(33)]
    L.append("// Velocity: the share of the range a velocity sits under full (Q12), velocity / 4 (33 knots).")
    L.append(fmt("TK_VELOCITY", vel))

    # pitch: 2^(i/256) in Q16
    ex = [int(round(65536 * 2 ** (i / 256.0))) for i in range(257)]
    L.append("// 2^(i / 256), Q16.")
    L.append(fmt("TK_EXP2", ex))

    # AGE: a sampler of the records' era, per category (AGE_PROFILE). In the order the voice runs them:
    #   compression  a block-rate compressor over TK_COMP_T (-22 dBFS of the voice): the slope 1 - 1/ratio (Q12);
    #   drive        into tanh with a small bias (the even harmonics), its level made up at rest (Q8, Q15, Q12);
    #   rate         a sample and hold at `rate` (no filter before it: what is above half the rate folds down, the old
    #                samplers' grit): its phase step a frame (Q16, 65,536 or more: every frame);
    #   resolution   the low bits dropped (rounded): 16 - bits;
    #   the colour   a mid band (700 Hz to 3 kHz) added, the reconstruction's two low pass poles at half the rate x the
    #                category's brightness, a high pass;
    #   wobble       a slow wobble of the pitch (cents x 16), heard on what rings;
    #   softening    a fade in at the attack (a rise a block, Q16).
    # Each grows with AGE along t = AGE / 100 to its category's value at 100. At 0 the chain is skipped.
    def lp_of(hz):
        return 32767 if hz >= 19000 else one_pole(hz)
    drive, slope, hold, drop, alp, ahp, wob, makeup, bias, mid, soft = ([] for _ in range(11))
    for (name, *_rest) in DAMP:
        P = AGE_PROFILE[name]
        for v in KNOTS:
            t = v / 100.0
            ratio = 1 + (P["ratio"] - 1) * t
            sl = 1 - 1 / ratio
            slope.append(int(round(4096 * sl)))
            # the compressor's makeup: what it takes off a -6 dBFS peak, given back before the drive, so that the
            # squeezed sound drives the saturation as hard as the dry one would have, and then the drive itself
            comp_makeup = 2 ** (math.log2(16384.0 / (32767 * 10 ** (-22 / 20))) * sl)
            dr = 10 ** (P["drive"] * t / 20) * comp_makeup
            b = 0.12 * t
            drive.append(int(round(256 * dr)))
            rate = RATE * (P["rate"] / RATE) ** (t ** 0.6) if v else RATE
            hold.append(min(65536, int(round(65536 * rate / RATE))))
            bits = 16 - (16 - P["bits"]) * t
            drop.append(int(16 - round(bits)) if v else 0)
            alp.append(32767 if v == 0 else lp_of(min(20000.0, 0.5 * rate * P["bright"])))
            ahp.append(0 if v == 0 else int(round(32768 * (1 - math.exp(-2 * math.pi * (20 + P["low_cut"] * t ** 1.5) / RATE)))))
            wob.append(int(round(16 * P["wobble"] * t ** 1.5)))
            slope_rest = dr * (1 - math.tanh(b) ** 2)
            makeup.append(int(round(4096 / slope_rest)))
    for v in KNOTS:
        t = v / 100.0
        bias.append(int(round(32768 * 0.12 * t)))
        mid.append(int(round(4096 * 0.9 * t ** 1.2)))
        soft.append(rise(0.004 * RATE * t ** 1.5))
    L.append("// AGE, per category (eight of 21 knots each) unless said: the compressor's slope (Q12), the drive (Q8), its")
    L.append("// makeup at rest (Q12), the sample and hold's step (Q16), the low bits dropped, the reconstruction's low pass")
    L.append("// (Q15), the high pass (Q15), the wobble (cents x 16); for all: the bias (Q15), the mid colour (Q12), the")
    L.append("// softening (a fade in's rise a block, Q16). At 0 the chain is skipped.")
    for n, vals in (("SLOPE", slope), ("DRIVE", drive), ("MAKEUP", makeup), ("HOLD", hold), ("DROP", drop), ("LP", alp),
                    ("HP", ahp), ("WOBBLE", wob), ("BIAS", bias), ("MID", mid), ("RISE", soft)):
        L.append(fmt("TK_AGE_" + n, vals, per=21))
    L.append("enum { TK_COMP_T = %d, TK_COMP_RELEASE = %d };   // -22 dBFS; the release a block (Q15, 60 ms)" % (
        int(round(32767 * 10 ** (-22 / 20))), int(round(32768 * (1 - math.exp(-BLOCK_S / 0.060))))))
    # log2(1 + i/256), Q16, for the compressor
    L.append(fmt("TK_LOG2", [int(round(65536 * math.log2(1 + i / 256.0))) for i in range(257)]))
    # the level AGE moves each category's strikes, made up from tools/makeup.json (lab: trinket_render <banks> agecal,
    # measured with none applied): dB at each knot; all of it is given back, so AGE is not a volume knob
    mk_path = os.path.join(os.path.dirname(__file__), "makeup.json")
    mk = json.load(open(mk_path)) if os.path.exists(mk_path) and "--no-makeup" not in sys.argv else {}
    lv = []
    for (name, *_rest) in DAMP:
        loss = mk.get(name, [0.0] * 21)
        lv += [int(round(4096 * 10 ** (-loss[i] / 20))) for i in range(21)]
    L.append("// AGE's makeup per category (Q12), from tools/makeup.json.")
    L.append(fmt("TK_AGE_LEVEL", lv, per=21))
    L.append("enum { TK_MID_LOW = %d, TK_MID_HIGH = %d };   // the colour's band: one pole each (Q15)" % (
        one_pole(700), one_pole(3000)))

    # tanh, 1,025 points from -4 to 4 (Q15), its last point twice
    th = [int(round(32767 * math.tanh(-4 + 8 * i / 1024.0))) for i in range(1025)] + [32767]
    L.append("// tanh(x) for x from -4 to 4 (1,025 points, Q15), the last point twice.")
    L.append(fmt("TK_TANH", th, "short", per=16))

    # SPACE: the room. Taps (frames) left and right, their gains (Q15), the feedback tap; wet (Q15), dry (Q15) and
    # feedback (Q15) by SPACE; the walls' low pass
    lt = [7.1, 13.9, 23.3, 37.1, 52.7]
    rt = [9.7, 17.3, 29.9, 43.1, 58.3]
    tg = [0.70, -0.55, 0.45, -0.36, 0.28]
    # the room runs at half the engine's rate (44,100): its sound is under the walls' 5.2 kHz low pass
    R2 = RATE / 2
    L.append("// SPACE: a small room at 44,100 frames a second (every second frame). Early reflections (its frames, Q15")
    L.append("// gains), left and right; one late path fed back.")
    L.append("enum { TK_ROOM_LINE = 4096, TK_ROOM_TAPS = 5, TK_ROOM_LATE = %d, TK_ROOM_WALL = %d };" % (
        int(round(67.3e-3 * R2)), int(round(32768 * (1 - math.exp(-2 * math.pi * 5200 / R2))))))
    L.append(fmt("TK_ROOM_LEFT", [int(round(x * 1e-3 * R2)) for x in lt]))
    L.append(fmt("TK_ROOM_RIGHT", [int(round(x * 1e-3 * R2)) for x in rt]))
    L.append(fmt("TK_ROOM_GAIN", [int(round(32768 * g)) for g in tg]))
    wet, dry, fb = [], [], []
    for v in KNOTS:
        t = v / 100.0
        wet.append(int(round(32767 * 0.55 * t ** 0.8)))
        dry.append(int(round(32767 * 10 ** (-4.0 * t ** 1.2 / 20))))
        fb.append(int(round(32768 * (0.20 + 0.38 * t))) if v else 0)
    L.append(fmt("TK_SPACE_WET", wet, per=21))
    L.append(fmt("TK_SPACE_DRY", dry, per=21))
    L.append(fmt("TK_SPACE_FEEDBACK", fb, per=21))

    # pan: cos and sin of 0..pi/2 in 33 steps (Q15)
    L.append("// Pan: constant power, 33 steps from left to right (Q15): left's gain, then right's is the reverse.")
    L.append(fmt("TK_PAN", [int(round(32767 * math.cos(math.pi / 2 * i / 32))) for i in range(33)]))

    # the wobble's sine, 256 points (Q15)
    L.append(fmt("TK_SINE", [int(round(32767 * math.sin(2 * math.pi * i / 256))) for i in range(256)], "short", per=16))
    # STRETCH: 50 % to 200 % in steps of 5, its ratio (a gesture's spacing) and the ratio's inverse (the varispeed, Q16)
    L.append("// STRETCH, 50 % to 200 % in steps of 5 (31): the ratio and its inverse (Q16).")
    L.append(fmt("TK_STRETCH_RATIO", [int(round(65536 * (50 + 5 * i) / 100.0)) for i in range(31)]))
    L.append(fmt("TK_STRETCH_INV", [int(round(65536 * 100.0 / (50 + 5 * i))) for i in range(31)]))
    # PITCH (pack 4): a semitone a value step of the knob's 0-100: the semitone each value plays, and the value each
    # semitone is set to (so that every one of -12 to +12 is reached, a detent each)
    L.append("// PITCH: each value's semitone (-12 to +12), and each semitone's value.")
    L.append(fmt("TK_SEMI_OF", [int(math.floor((v - 50) * 0.24 + 0.5)) for v in range(101)], "signed char", per=21))
    L.append(fmt("TK_VALUE_OF_SEMI", [50 + int(math.floor(s * 100 / 24.0 + 0.5)) if s >= 0 else 50 - int(math.floor(-s * 100 / 24.0 + 0.5)) for s in range(-12, 13)], per=25))
    L.append("")
    L.append("#endif")
    open(OUT, "w").write("\n".join(L) + "\n")


if __name__ == "__main__":
    main()
