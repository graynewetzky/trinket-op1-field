#!/usr/bin/env python3
"""TRINKET's library: which recordings play on which key, and how they are prepared.

Builds, for each of the eight categories, its banks (16-bit mono PCM, zones one after another, each followed by two
silent frames; at most 529,200 frames a bank), the pack's chunk files for them (<out>/trinket/sNN_CC.fnr) and writes
`trinket_map.h` (the zones, the articulations, the gestures and the keys) and
`SOURCES.md` (every recording used, its source, author and licence, and what was done to it).

    python3 -I examples/trinket/tools/trinket_library.py --source <vcsl folder> --prep <trinket_prep> --out <bank folder>

The recordings and the banks stay outside the repository. Every recording is from the Versilian Community Sample
Library (VCSL), CC0 1.0, at the commit named below.
"""

import argparse
import concurrent.futures
import json
import math
import os
import subprocess
import sys

VCSL_COMMIT = "c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e"
VCSL_URL = "https://github.com/sgossner/VCSL/blob/" + VCSL_COMMIT + "/"
ENGINE_RATE = 88200
SLOT_BYTES = 2097152            # one category in memory at a time (2 MiB): its bank lies behind the loader's
STAGING_BYTES = 32896          # staging area (REEL's loader), at the slot's start
BANK_FRAMES = 529200           # FUNERAL's loader: one sample's room (FF_ROOM_MONO)
LINE = 32                      # the loader places each sample in whole 32-byte lines
PAYLOAD_MOST = 32768           # a chunk file's PCM
FNR_RATE = 44100               # the loader's format word (FF_RATE); the zones' own rates are in trinket_map.h
FIRST_ID = 1                   # the loader's sample ids: 1 to 63
TARGET_K200 = -23.0            # every instrument's loudest strike, K-weighted over its first 200 ms (dB)
PEAK_MOST_DB = -1.0            # no zone may play louder than this at velocity 127 and DYNAMICS 50

I = "Idiophones/Struck Idiophones/"
M = "Membranophones/Struck Membranophones/"

CATEGORIES = ["CHIME", "BLOCK", "BELL", "SHAKE", "SCRAPE", "JINGLE", "SKIN", "JUNK"]

# flags of an articulation
HELD = 1          # a roll or a sweep (it plays out whole: pack 3)
REVERSE = 2       # played backwards (its zones are stored forwards)
STRETCHY = 4      # a recorded performance that STRETCH's varispeed reads slower or faster (pack 5): every held one,
                  # the scrapes, the shakes and the recorded double


def art(name, layers=None, like=None, **o):
    """An articulation: `layers` (soft to loud) of round-robin takes, or `like` another articulation's zones."""
    a = {"name": name, "layers": layers, "like": like}
    a.update(o)
    return a


def gesture(name, steps, **o):
    """A gesture: steps of (articulation, at, gain dB, cents). `at` in 96ths of a beat (24 a sixteenth), or a string
    "<n>ms" for a time that does not follow the tempo (a flam's grace note)."""
    return art(name, like=None, steps=steps, **o)


def rr(prefix, n, suffix=""):
    return [prefix + str(i) + suffix for i in range(1, n + 1)]


LIB = {}

# ---------------------------------------------------------------- CHIME: mark tree, bell tree
BT = I + "Bell Tree/"
MT = I + "Mark Trees/Legacy/"
LIB["CHIME"] = dict(rate=32000, keys=[
    art("CHIME C", [[BT + "Individual/BellTree_Hit_C5_rr1_Mid.wav"]], most=1.6, fade_ms=500),            # F
    art("CHIME C SHORT", like="CHIME C", damp=55),                                                         # F#
    art("CHIME D", [[BT + "Individual/BellTree_Hit_D5_rr1_Mid.wav"]], most=1.6, fade_ms=500),            # G
    art("CHIME D SHORT", like="CHIME D", damp=55),                                                         # G#
    art("CHIME E", [[BT + "Individual/BellTree_Hit_E5_rr1_Mid.wav"]], most=1.6, fade_ms=500),            # A
    art("CHIME E SHORT", like="CHIME E", damp=55),                                                         # A#
    art("CHIME F#", [[BT + "Individual/BellTree_Hit_F#5_rr1_Mid.wav"]], most=1.6, fade_ms=500),          # B
    art("CHIME G#", [[BT + "Individual/BellTree_Hit_G#5_rr1_Mid.wav"]], most=1.6, fade_ms=500),          # C
    art("CHIME G# SHORT", like="CHIME G#", damp=55),                                                       # C#
    art("CHIME A#", [[BT + "Individual/BellTree_Hit_A#5_rr1_Mid.wav"]], most=1.6, fade_ms=500),          # D
    art("BELL TREE DOWN", [[BT + "Stroke/BellTree_Stroke_3_Mid.wav"]], gain_db=-2, most=2.6, fade_ms=700, measure="all", held=1),  # D#
    art("BELL TREE", [[BT + "Stroke/BellTree_Stroke_6_Mid.wav"]], gain_db=-4, most=2.6, fade_ms=700, measure="all", held=1),       # E
    art("SWEEP DOWN", [[MT + "windchimes_desc1.wav"]], most=4.0, fade_ms=900, measure="all", held=1),     # F
    art("SWEEP DOWN REV", like="SWEEP DOWN", reverse=1, held=1),                                           # F#
    art("SWEEP UP", [[MT + "windchimes_asc1.wav"]], most=3.2, fade_ms=900, measure="all", held=1),        # G
    art("SWEEP UP REV", like="SWEEP UP", reverse=1, held=1),                                               # G#
    art("SWEEP FAST", [[MT + "windchimes_fastAsc1.wav"]], most=1.6, fade_ms=500, measure="all", held=1),  # A
    art("SWEEP FAST REV", like="SWEEP FAST", reverse=1, held=1),                                           # A#
    art("SHIMMER", [[MT + "windchimes_random.wav"]], start=3.0, length=2.6, fade_ms=600, measure="all", held=1),  # B
    gesture("CASCADE DOWN", [("CHIME A#", "0ms", 0, 0), ("CHIME G#", "55ms", -2, 0), ("CHIME F#", "105ms", -3, 0),
                             ("CHIME E", "160ms", -5, 0), ("CHIME D", "220ms", -6, 0), ("CHIME C", "290ms", -8, 0)]),  # C
    gesture("CASCADE UP", [("CHIME C", "0ms", -8, 0), ("CHIME D", "60ms", -6, 0), ("CHIME E", "115ms", -5, 0),
                           ("CHIME F#", "165ms", -3, 0), ("CHIME G#", "210ms", -2, 0), ("CHIME A#", "250ms", 0, 0)]),  # C#
    gesture("TWINKLE", [("CHIME G#", 0, -2, 0), ("CHIME E", 12, -6, 0), ("CHIME A#", 24, -4, 0), ("CHIME F#", 36, -8, 0)]),  # D
    art("BELL TREE REV", like="BELL TREE", reverse=1, held=1),                                             # D#
    gesture("SWEEP + CHIME", [("SWEEP DOWN", 0, 0, 0), ("CHIME C", 96, -4, 0)]),                         # E: a transition
])

# ---------------------------------------------------------------- BLOCK: woodblocks, claves, log drum, slapstick
WB = I + "Woodblock/"
CL = I + "Claves/"
SD = I + "Slit Drum/"
LIB["BLOCK"] = dict(rate=44100, keys=[
    art("WOOD HIGH", [[WB + "wood_click_pp_rr1.wav", WB + "wood_click_pp_rr2.wav", WB + "wood_click_pp_rr3.wav"],
                      [WB + "wood_click_mp.wav"], [WB + "wood_click_f_rr1.wav", WB + "wood_click_f_rr2.wav"],
                      [WB + "wood_click_ff.wav"]], most=0.35, group="wood1"),                                # F
    art("WOOD HIGH MUTE", like="WOOD HIGH", damp=70),                                                      # F#
    art("WOOD LOW", [[WB + "wood_click3_vl1.wav"], [WB + "wood_click3_vl2.wav"]], most=0.4),             # G
    art("WOOD LOW MUTE", like="WOOD LOW", damp=70),                                                        # G#
    art("CLAVES", [[CL + "Claves1_Hit_v1_rr1_Mid.wav"], [CL + "Claves1_Hit_v2_rr1_Mid.wav"],
                   [CL + "Claves1_Hit_v3_rr1_Mid.wav"]], most=0.45),                                       # A
    art("CLAVES 2", [[CL + "Claves2_Hit_v1_rr1_Mid.wav"], [CL + "Claves2_Hit_v2_rr1_Mid.wav"],
                     [CL + "Claves2_Hit_v3_rr1_Mid.wav"]], most=0.4),                                      # A#
    art("STICKS", [[CL + "Legacy/claves_mp.wav"], [CL + "Legacy/claves_mf.wav", CL + "Legacy/claves_mf_2.wav",
                   CL + "Legacy/claves_mf_3.wav"], [CL + "Legacy/claves_ff.wav"]], most=0.3),             # B
    art("LOG HIGH", [[SD + "LogDrumHi_MedM_v1_rr1_Sum.wav"], [SD + "LogDrumHi_MedM_v2_rr1_Sum.wav"],
                     [SD + "LogDrumHi_MedM_v3_rr1_Sum.wav"]], most=0.7),                                   # C
    art("LOG HIGH MUTE", like="LOG HIGH", damp=65),                                                        # C#
    art("LOG LOW", [[SD + "LogDrumLo_MedM_v1_rr1_Sum.wav"], [SD + "LogDrumLo_MedM_v2_rr1_Sum.wav"],
                    [SD + "LogDrumLo_MedM_v3_rr1_Sum.wav"]], most=0.6),                                    # D
    art("LOG LOW MUTE", like="LOG LOW", damp=65),                                                          # D#
    art("WOOD HOLLOW", [[WB + "wood_click2_mp.wav"]], most=0.6),                                          # E
    art("SLAPSTICK", gain_db=-3, layers=[[I + "Slapstick/slapstick_quiet_rr1.wav", I + "Slapstick/slapstick_quiet_rr2.wav"],
                      [I + "Slapstick/slapstick_rr1.wav", I + "Slapstick/slapstick_rr2.wav",
                       I + "Slapstick/slapstick_rr3.wav"]], most=0.3),                                     # F
    art("TEMPLE 1", like="LOG HIGH", cents=-700),                                                          # F#
    art("TEMPLE 2", like="LOG HIGH", cents=-400),                                                          # G
    art("TEMPLE 3", like="LOG HIGH", cents=-200),                                                          # G#
    art("TEMPLE 4", like="LOG HIGH", cents=100),                                                           # A
    art("TEMPLE 5", like="LOG HIGH", cents=300),                                                           # A#
    art("WOOD PICCOLO", like="WOOD HIGH", cents=500),                                                      # B
    gesture("WOOD DOUBLE", [("WOOD HIGH", 0, 0, 0), ("WOOD HIGH", 12, -5, 0)]),                         # C
    gesture("CLAVES FLAM", [("CLAVES", "0ms", -11, 0), ("CLAVES", "28ms", 0, 0)]),                      # C#
    gesture("LOG PAIR", [("LOG LOW", 0, 0, 0), ("LOG HIGH", 24, -3, 0)]),                               # D
    gesture("WOOD TRIPLET", [("WOOD HIGH", 0, 0, 0), ("WOOD HIGH", 16, -6, 0), ("WOOD HIGH", 32, -4, 0)]),  # D#
    gesture("TEMPLE RUN", [("TEMPLE 5", 0, -3, 0), ("TEMPLE 4", 12, -5, 0), ("TEMPLE 2", 24, -4, 0),
                           ("TEMPLE 1", 36, 0, 0)]),                                                       # E
])

# ---------------------------------------------------------------- BELL: cowbells, agogo, hand bells
CB = I + "Cowbells/"
AG = I + "Agogo Bells/"
HB = I + "Hand Bells, Nepalese/"
LIB["BELL"] = dict(rate=44100, keys=[
    art("COWBELL", [[CB + "Cowbell1_Normal_v2_rr1_Mid.wav"], [CB + "Cowbell1_Normal_v3_rr1_Mid.wav"]], most=0.55, group="cow1"),  # F
    art("COWBELL MUTE", [[CB + "Cowbell1_Muted_v2_rr1_Mid.wav"], [CB + "Cowbell1_Muted_v3_rr1_Mid.wav"]], most=0.45, group="cow1"),  # F#
    art("COWBELL OPEN", [[CB + "Cowbell1_Hit_v2_rr1_Mid.wav"], [CB + "Cowbell1_Hit_v3_rr1_Mid.wav"],
                         [CB + "Cowbell1_Hit_v4_rr1_Mid.wav"]], most=0.6, group="cow1"),                   # G
    art("COW OPEN DAMP", like="COWBELL OPEN", damp=60),                                                # G#
    art("COW LOW", [[CB + "Cowbell2_Normal_v2_rr1_Mid.wav"], [CB + "Cowbell2_Normal_v3_rr1_Mid.wav"]], most=0.55, group="cow2"),  # A
    art("COW LOW MUTE", [[CB + "Cowbell2_Muted_v2_rr1_Mid.wav"], [CB + "Cowbell2_Muted_v3_rr1_Mid.wav"]], most=0.45, group="cow2"),  # A#
    art("COW LOW DOUBLE", [[CB + "Cowbell2_Double_v2_rr1_Mid.wav"], [CB + "Cowbell2_Double_v3_rr1_Mid.wav"]], most=0.55, group="cow2"),  # B
    art("AGOGO HIGH", [[AG + "Agogo_High_v1_rr1_Mid.wav"], [AG + "Agogo_High_v2_rr1_Mid.wav"],
                       [AG + "Agogo_High_v3_rr1_Mid.wav"]], most=0.65, group="agogo"),                     # C
    art("AGOGO HIGH DAMP", like="AGOGO HIGH", damp=60),                                                    # C#
    art("AGOGO LOW", [[AG + "Agogo_Low_v1_rr1_Mid.wav"], [AG + "Agogo_Low_v2_rr1_Mid.wav"]], most=0.9, group="agogo"),  # D
    art("AGOGO LOW DAMP", like="AGOGO LOW", damp=60),                                                      # D#
    art("OLD AGOGO", [[AG + "Legacy/agogoBell3_f_1.wav", AG + "Legacy/agogoBell3_f_2.wav"],
                      [AG + "Legacy/agogoBell3_ff_1.wav", AG + "Legacy/agogoBell3_ff_2.wav",
                       AG + "Legacy/agogoBell3_ff_3.wav"]], most=0.6),                                     # E
    art("HAND BELL", [[HB + "HB_1.wav"]], most=1.4, fade_ms=400),                                         # F
    art("HAND BELL 2", [[HB + "HB_2.wav"]], most=0.9, fade_ms=300),                                       # F#
    art("HAND BELL 3", [[HB + "HB_3.wav"]], most=1.4, fade_ms=400),                                       # G
    art("OLD AGOGO 2", [[AG + "Legacy/agogoBell2_mp_1.wav", AG + "Legacy/agogoBell2_mp_2.wav"],
                        [AG + "Legacy/agogoBell2_mf_1.wav"]], most=0.6),                                   # G#
    art("COWBELL DOWN", like="COWBELL", cents=-500),                                                       # A
    art("HAND BELL DAMP", like="HAND BELL", damp=55),                                                      # A#
    art("COWBELL UP", like="COWBELL", cents=400),                                                          # B
    gesture("AGOGO PAIR", [("AGOGO HIGH", 0, 0, 0), ("AGOGO LOW", 24, -2, 0)]),                         # C
    gesture("COWBELL FLAM", [("COWBELL", "0ms", -10, 0), ("COWBELL", "24ms", 0, 0)]),                   # C#
    gesture("AGOGO FIGURE", [("AGOGO LOW", 0, 0, 0), ("AGOGO HIGH", 24, -4, 0), ("AGOGO HIGH", 36, -7, 0),
                             ("AGOGO LOW", 48, -3, 0)]),                                                   # D
    gesture("COWBELL CHOKE", [("COWBELL OPEN", 0, 0, 0), ("COWBELL MUTE", 12, -6, 0)]),                 # D#
    None,                                                                                                   # E
])

# ---------------------------------------------------------------- SHAKE: shakers, cabasa
LS = I + "Shaker, Large/"
SS = I + "Shaker, Small/"
CA = I + "Cabasa/"
LIB["SHAKE"] = dict(rate=44100, keys=[
    art("SHAKER", [[LS + "LShaker_Hit_rr1_Mid.wav", LS + "LShaker_Hit_rr2_Mid.wav"]], most=0.4, group="lshaker"),  # F
    art("SHAKER UP", [[LS + "LShaker_Shake1U_rr1_Mid.wav", LS + "LShaker_Shake1U_rr4_Mid.wav"]], most=0.6, group="lshaker"),  # F#
    art("SHAKER DOWN", [[LS + "LShaker_Shake1D_rr2_Mid.wav", LS + "LShaker_Shake1D_rr3_Mid.wav"]], most=0.6, group="lshaker"),  # G
    art("SMALL UP", [[SS + "Mid_ShakerDouble_Up_rr1.wav", SS + "Mid_ShakerDouble_Up_rr2.wav"]], most=0.2, group="sshaker"),  # G#
    art("SMALL DOWN", [[SS + "Mid_ShakerDouble_Down_rr1.wav", SS + "Mid_ShakerDouble_Down_rr2.wav"]], most=0.25, group="sshaker"),  # A
    art("TIGHT HIGH UP", [[SS + "Mid_ShakerHighFaster_Up_rr1.wav", SS + "Mid_ShakerHighFaster_Up_rr2.wav"]], most=0.18, group="sshaker"),  # A#
    art("TIGHT HIGH DOWN", [[SS + "Mid_ShakerHighFaster_Down_rr1.wav", SS + "Mid_ShakerHighFaster_Down_rr2.wav"]], most=0.18, group="sshaker"),  # B
    art("TIGHT LOW UP", [[SS + "Mid_ShakerLowFaster_Up_rr1.wav", SS + "Mid_ShakerLowFaster_Up_rr2.wav"]], most=0.15, group="sshaker"),  # C
    art("TIGHT LOW DOWN", [[SS + "Mid_ShakerLowFaster_Down_rr1.wav", SS + "Mid_ShakerLowFaster_Down_rr2.wav"]], most=0.15, group="sshaker"),  # C#
    art("SHAKER SLAP", [[SS + "Mid_Shaker_Slap_rr1.wav", SS + "Mid_Shaker_Slap_rr2.wav"]], most=0.5, group="sshaker"),  # D
    art("OLD SHAKE", [[I + "Shaker - Legacy/shake1.wav", I + "Shaker - Legacy/shake2.wav"]], most=0.2),  # D#
    art("CABASA", [[CA + "Cabasa1_Hit_rr1_Mid.wav", CA + "Cabasa1_Hit_rr2_Mid.wav"]], most=0.35, group="cabasa"),  # E
    art("CABASA TWIST", [[CA + "Cabasa1_Rub_v1_rr1_Mid.wav", CA + "Cabasa1_Rub_v1_rr2_Mid.wav"],
                         [CA + "Cabasa1_Rub_v2_rr1_Mid.wav", CA + "Cabasa1_Rub_v2_rr2_Mid.wav"]], most=0.6, group="cabasa"),  # F
    art("SHAKER BACK", like="SHAKER DOWN", reverse=1),                                                     # F#
    art("CABASA BACK", like="CABASA TWIST", reverse=1),                                                    # G
    None,                                                                                                   # G#
    art("SHAKER ROLL", [[SS + "Mid_Shaker_Roll_Fast_rr1.wav"]], most=2.4, fade_ms=300, measure="all", held=1, group="sroll"),  # A
    art("SHAKER ROLL 2", [[SS + "Mid_Shaker_Roll_Fast_rr2.wav"]], most=2.4, fade_ms=300, measure="all", held=1, group="sroll"),  # A#
    None,                                                                                                   # B
    gesture("SHAKE 16THS", [("SHAKER DOWN", 0, 0, 0), ("TIGHT HIGH UP", 24, -7, 0), ("TIGHT HIGH DOWN", 48, -3, 0),
                            ("TIGHT HIGH UP", 72, -8, 0)]),                                                # C
    gesture("SHAKE BURST", [("TIGHT LOW DOWN", 0, -9, 0), ("TIGHT LOW UP", 12, -7, 0), ("TIGHT HIGH DOWN", 24, -5, 0),
                            ("SHAKER", 36, 0, 0)]),                                                        # C#
    gesture("SHAKE PICKUP", [("TIGHT HIGH UP", 0, -10, 0), ("TIGHT HIGH DOWN", 8, -8, 0), ("SHAKER DOWN", 16, 0, 0)]),  # D
    gesture("CABASA BURST", [("CABASA", 0, -6, 0), ("CABASA", 12, -4, 0), ("CABASA", 24, 0, 0)]),         # D#
    None,                                                                                                   # E
])

# ---------------------------------------------------------------- SCRAPE: guiro, vibraslap, ratchet, scrapes
GU = I + "Guiro/"
VS = I + "Vibraslap/Legacy/"
RA = I + "Ratchet/"
BTL = I + "Bell Tree - Legacy/"
LIB["SCRAPE"] = dict(rate=44100, keys=[
    art("GUIRO SHORT", [[GU + "Legacy/guiro_short.wav", GU + "Legacy/guiro_short2.wav", GU + "Legacy/guiro_short3.wav",
                         GU + "Legacy/guiro_short4.wav", GU + "Legacy/guiro_short5.wav"]], most=0.35, group="oldguiro"),  # F
    art("GUIRO TAP", [[GU + "Guiro_Hit_rr1_Mid.wav", GU + "Guiro_Hit_rr2_Mid.wav"]], most=0.5, group="guiro"),  # F#
    art("GUIRO LONG", [[GU + "Legacy/guiro_long.wav", GU + "Legacy/guiro_long2.wav", GU + "Legacy/gurio_long4.wav"]],
        most=0.8, measure="all", group="oldguiro"),                                                         # G
    art("GUIRO FAST", [[GU + "Guiro_Fast_rr1_Mid.wav"]], most=1.0, measure="all", group="guiro"),          # G#
    art("GUIRO MED", [[GU + "Guiro_Med_rr1_Mid.wav"]], most=1.3, measure="all", held=1, group="guiro"),   # A
    art("GUIRO SLOW", [[GU + "Guiro_Slow_rr2_Mid.wav"]], most=1.9, measure="all", held=1, group="guiro"), # A#
    art("GUIRO SWEEP", [[GU + "Legacy/guiro_superlong.wav"]], most=0.9, measure="all", group="oldguiro"),  # B
    art("VIBRASLAP", [[VS + "vibraslap_rr1.wav", VS + "vibraslap_rr3.wav"]], most=1.9, fade_ms=500, rate=32000, measure="all"),  # C
    art("VIBRASLAP DAMP", like="VIBRASLAP", damp=55),                                                      # C#
    art("RATCHET", [[RA + "Ratchet1_Crank_rr1_Mid.wav", RA + "Ratchet1_Crank_rr3_Mid.wav",
                     RA + "Ratchet2_Crank_v1_rr1_Mid.wav", RA + "Ratchet2_Crank_v1_rr2_Mid.wav"]], most=0.6),  # D
    art("RATCHET FAST", [[RA + "Ratchet1_Fast_rr1_Mid.wav"]], most=1.6, fade_ms=200, rate=32000, measure="all", held=1, group="ratchetrun"),  # D#
    art("RATCHET SLOW", [[RA + "Ratchet2_Slow_rr1_Mid.wav"]], most=1.8, fade_ms=200, rate=32000, measure="all", held=1, group="ratchetrun"),  # E
    art("METAL SCRAPE", [[BTL + "bell_tree_metalscrape1.wav"]], gain_db=-5, most=1.8, fade_ms=500, rate=32000, measure="all", held=1),  # F
    art("WOOD SCRAPE", [[BTL + "bell_tree_woodscrape1.wav"]], gain_db=-5, most=1.6, fade_ms=500, rate=32000, measure="all", held=1),  # F#
    art("BELL SCRAPE", [[BTL + "bell_tree_scrape1.wav"]], gain_db=-5, most=1.6, fade_ms=500, rate=32000, measure="all", held=1),  # G
    art("GUIRO BACK", like="GUIRO LONG", reverse=1),                                                       # G#
    art("VIBRASLAP BACK", like="VIBRASLAP", reverse=1),                                                    # A
    art("METAL BACK", like="METAL SCRAPE", reverse=1, held=1),                                             # A#
    None,                                                                                                   # B
    gesture("GUIRO LONG-SHRT", [("GUIRO LONG", 0, 0, 0), ("GUIRO SHORT", 48, -3, 0), ("GUIRO SHORT", 72, -5, 0)]),  # C
    gesture("GUIRO CHA", [("GUIRO SHORT", 0, -2, 0), ("GUIRO SHORT", 24, -5, 0), ("GUIRO LONG", 48, 0, 0)]),  # C#
    gesture("RATCHET DOUBLE", [("RATCHET", 0, 0, 0), ("RATCHET", 24, -4, 0)]),                          # D
    gesture("SCRAPE + SLAP", [("GUIRO FAST", 0, -3, 0), ("VIBRASLAP", 48, 0, 0)]),                      # D#
    None,                                                                                                   # E
])

# ---------------------------------------------------------------- JINGLE: tambourines, sleigh bells
T1 = I + "Tambourine 1/"
T2 = I + "Tambourine 2/"
T3 = I + "Tambourine 3 - Legacy/"
T4 = I + "Tambourine 4 - Legacy/"
T5 = I + "Tambourine 5 - Legacy/"
SB = I + "Sleigh Bells/"
LIB["JINGLE"] = dict(rate=44100, keys=[
    art("TAMBOURINE", [[T5 + "tamb3_rr%d.wav" % i for i in range(1, 9)]], most=0.3),                     # F
    art("TAMB MUTE", like="TAMBOURINE", damp=60),                                                          # F#
    art("TAMB OPEN", [[T1 + "Tamb1_Hit_v1_rr1_Mid.wav"], [T1 + "Tamb1_Hit_v2_rr1_Mid.wav"]], most=0.7, group="tamb1"),  # G
    art("TAMB 2", [[T2 + "Tamb2_Hit_v1_rr1_Mid.wav"], [T2 + "Tamb2_Hit_v2_rr2_Mid.wav"]], most=0.6, group="tamb2"),  # G#
    art("TAMB BRIGHT", [[T4 + "tamb2_rr%d.wav" % i for i in range(1, 5)]], most=0.3),                    # A
    art("TAMB UP", [[T3 + "tambourine_up_rr1.wav", T3 + "tambourine_up_rr2.wav"]], most=0.3, group="tamb3"),  # A#
    art("TAMB DOWN", [[T3 + "tambourine_down_rr1.wav", T3 + "tambourine_down_rr2.wav"]], most=0.45, group="tamb3"),  # B
    art("TAMB SHAKE", [[T1 + "Tamb1_Shake_rr1_Mid.wav", T1 + "Tamb1_Shake_rr2_Mid.wav"]], most=0.7, group="tamb1"),  # C
    art("TAMB SHAKE 2", [[T2 + "Tamb2_Shake_rr3_Mid.wav", T2 + "Tamb2_Shake_rr4_Mid.wav"]], most=0.6, group="tamb2"),  # C#
    art("SLEIGH", [[SB + "Sleighbells_Hit_rr1_Mid.wav", SB + "Sleighbells_Hit_rr2_Mid.wav"]], most=0.95, fade_ms=350, group="sleigh"),  # D
    art("SLEIGH MUTE", like="SLEIGH", damp=60),                                                            # D#
    art("OLD SLEIGH", [[SB + "sleighbell2_hit_2.wav"], [SB + "sleighbell2_hit_loud.wav"]], most=1.0, fade_ms=350),  # E
    art("TAMB ROLL", [[T1 + "Tamb1_Roll_v3_rr1_Mid.wav"]], most=2.2, fade_ms=250, rate=32000, measure="all", held=1),  # F
    art("TAMB ROLL 2", [[T2 + "Tamb2_Roll_v3_rr1_Mid.wav"]], most=2.2, fade_ms=250, rate=32000, measure="all", held=1),  # F#
    art("OLD ROLL FAST", [[T4 + "tamb2_rollFast.wav"]], most=2.2, fade_ms=250, rate=32000, measure="all", held=1),  # G
    art("OLD ROLL SLOW", [[T4 + "tamb2_rollSlow.wav"]], most=2.2, fade_ms=250, rate=32000, measure="all", held=1),  # G#
    art("SLEIGH SHAKE", [[SB + "sleighbell1_shake1.wav"]], most=2.2, fade_ms=300, rate=32000, measure="all", held=1),  # A
    art("SLEIGH SHAKE 2", [[SB + "sleighbell2_shake1.wav"]], most=2.2, fade_ms=300, rate=32000, measure="all", held=1),  # A#
    art("TAMB BACK", like="TAMB OPEN", reverse=1),                                                         # B
    gesture("TAMB FLAM", [("TAMBOURINE", "0ms", -10, 0), ("TAMBOURINE", "26ms", 0, 0)]),                # C
    gesture("SHAKE + HIT", [("TAMB SHAKE", 0, -4, 0), ("TAMBOURINE", 24, 0, 0)]),                       # C#
    gesture("TAMB 16THS", [("TAMBOURINE", 0, 0, 0), ("TAMB MUTE", 24, -8, 0), ("TAMBOURINE", 48, -3, 0),
                           ("TAMB MUTE", 72, -9, 0)]),                                                     # D
    art("SLEIGH BACK", like="SLEIGH", reverse=1),                                                          # D#
    art("ROLL BACK", like="TAMB ROLL", reverse=1, held=1),                                                 # E
])

# ---------------------------------------------------------------- SKIN: congas, bongos, darbuka, frame drum
CO = M + "Conga/"
BO = M + "Bongos/"
DA = M + "Darbuka/"
FD = M + "Frame Drum/"


def vr(prefix, vs, rrs, suffix, soft_once=False):
    """Velocity layers vs of takes rrs; soft_once: the softest layer keeps one take (memory goes to the louder)."""
    return [[prefix + "_v%d_rr%d%s" % (v, r, suffix) for r in (rrs[:1] if soft_once and i == 0 else rrs)]
            for i, v in enumerate(vs)]


LIB["SKIN"] = dict(rate=32000, keys=[
    art("CONGA", vr(CO + "Conga_HitN", [1, 2, 3], [1, 2], "_Sum.wav", True), most=0.42, group="conga"),          # F
    art("CONGA MUTE", vr(CO + "Conga_HitFM", [1, 2], [1, 2], "_Sum.wav", True), most=0.3, group="conga"),       # F#
    art("QUINTO", vr(CO + "Quinto_HitN", [1, 2, 3], [1, 2], "_Sum.wav", True), most=0.38, group="quinto"),      # G
    art("QUINTO MUTE", vr(CO + "Quinto_HitFM1", [1, 2], [1, 2], "_Sum.wav", True), most=0.3, group="quinto"),   # G#
    art("TUMBA", vr(CO + "Tumba_HitN", [2, 3, 4], [1, 2], "_Sum.wav", True), most=0.45, group="tumba"),         # A
    art("TUMBA MUTE", vr(CO + "Tumba_HitFM", [2, 3, 4], [1, 2], "_Sum.wav", True), most=0.3, group="tumba"),    # A#
    art("BONGO HIGH", vr(BO + "BongoH_Hit1", [1, 2, 3], [1, 2], "_Mid.wav", True), most=0.35, group="bongoh"),   # B
    art("BONGO LOW", vr(BO + "BongoL_Hit1", [1, 2, 3], [1, 2], "_Mid.wav", True), most=0.38, group="bongol"),   # C
    art("BONGO HIGH MUTE", vr(BO + "BongoH_HitMuted1", [1, 2, 3], [1, 2], "_Mid.wav", True), most=0.25, group="bongoh"),  # C#
    art("DARBUKA DOUM", [[DA + "Darbuka_1_hit_vl1_rr1.wav", DA + "Darbuka_1_hit_vl1_rr2.wav"],
                         [DA + "Darbuka_1_hit_vl2_rr1.wav", DA + "Darbuka_1_hit_vl2_rr2.wav"]], most=0.5),  # D
    art("BONGO LOW MUTE", vr(BO + "BongoL_HitMuted2", [1, 2, 3], [1, 2], "_Mid.wav", True), most=0.25, group="bongol"),  # D#
    art("DARBUKA TEK", [[DA + "Darbuka_2_hit_vl1_rr1.wav"],
                        [DA + "Darbuka_2_hit_vl2_rr1.wav", DA + "Darbuka_2_hit_vl2_rr2.wav"]], most=0.35),  # E
    art("DARBUKA KA", [[DA + "Darbuka_3_hit_vl1_rr1.wav"],
                       [DA + "Darbuka_3_hit_vl2_rr1.wav", DA + "Darbuka_3_hit_vl2_rr2.wav"]], most=0.3),  # F
    art("DARBUKA SLAP", [[DA + "Darbuka_4_hit_vl1_rr1.wav"],
                         [DA + "Darbuka_4_hit_vl2_rr1.wav", DA + "Darbuka_4_hit_vl2_rr2.wav"]], most=0.35),  # F#
    art("DARBUKA RIM", [[DA + "Darbuka_5_hit_vl1_rr1.wav"],
                        [DA + "Darbuka_5_hit_vl2_rr1.wav", DA + "Darbuka_5_hit_vl2_rr2.wav"]], most=0.3),  # G
    art("FRAME MUTE", vr(FD + "HDrumL_HitMuted", [2, 3], [1, 2], "_Sum.wav", True), most=0.35, group="frame"),  # G#
    art("FRAME DRUM", vr(FD + "HDrumL_Hit", [2, 3], [1, 2], "_Sum.wav", True), most=0.65, fade_ms=200, group="frame"),  # A
    art("SM FRAME MUTE", [[FD + "HDrumS_HitMuted_v3_rr1_Sum.wav", FD + "HDrumS_HitMuted_v3_rr2_Sum.wav"]], most=0.3, group="sframe"),  # A#
    art("SMALL FRAME", [[FD + "HDrumS_Hit_v3_rr1_Sum.wav", FD + "HDrumS_Hit_v3_rr2_Sum.wav"]], most=0.55, fade_ms=200, group="sframe"),  # B
    gesture("CONGA FLOURISH", [("QUINTO", 0, -4, 0), ("QUINTO", 16, -6, 0), ("CONGA", 32, -2, 0), ("TUMBA", 48, 0, 0)]),  # C
    art("BONGO ROLL", [[BO + "BongoH_Roll_v2_rr1_Mid.wav"], [BO + "BongoH_Roll_v3_rr1_Mid.wav"]], most=1.4,
        fade_ms=250, measure="all", held=1, group="broll"),                                     # C#
    gesture("TUMBAO", [("CONGA MUTE", 0, -6, 0), ("CONGA", 36, 0, 0), ("CONGA", 48, -3, 0)]),           # D
    art("BONGO LOW ROLL", [[BO + "BongoL_Roll_v2_rr1_Mid.wav"], [BO + "BongoL_Roll_v3_rr1_Mid.wav"]], most=1.4,
        fade_ms=250, measure="all", held=1, group="broll"),                                     # D#
    gesture("MARTILLO", [("BONGO HIGH", 0, 0, 0), ("BONGO HIGH MUTE", 24, -8, 0), ("BONGO HIGH MUTE", 48, -6, 0),
                         ("BONGO LOW", 72, -2, 0)]),                                                       # E
])

# ---------------------------------------------------------------- JUNK: brake drums, anvil, a crate (cajon), spring
BD = I + "Brake Drum/"
AN = I + "Anvil/"
CJ = I + "Cajon/"
LIB["JUNK"] = dict(rate=32000, keys=[
    art("BRAKE DRUM", vr(BD + "BrakeDrum1_Hammer", [1, 2, 3], [1], "_Mid.wav"), most=0.6, group="brake1"),  # F
    art("BRAKE SOFT", vr(BD + "BrakeDrum1_YarnM", [2, 3], [1], "_Mid.wav"), most=0.6, group="brake1"),     # F#
    art("BRAKE 2", vr(BD + "BrakeDrum2_Hammer1", [1, 2], [1], "_Mid.wav"), most=0.6, group="brake2"),      # G
    art("BRAKE 2 DAMP", like="BRAKE 2", damp=60),                                                          # G#
    art("BRAKE RING", vr(BD + "BrakeDrum1_Susp", [1, 3], [1], "_Mid.wav"), most=1.2, fade_ms=350, group="brake1"),  # A
    art("PIPE", vr(BD + "BrakeDrum2_Hammer3", [1, 2, 3], [1], "_Mid.wav"), most=0.7, group="brake2"),      # A#
    art("ANVIL", vr(AN + "Anvil_Hit1", [1, 2, 3], [1], "_Mid.wav"), most=0.9, fade_ms=300, group="anvil"),  # B
    art("ANVIL 2", vr(AN + "Anvil_Hit2", [1, 2, 3], [1], "_Mid.wav"), most=0.8, fade_ms=300, group="anvil"),  # C
    art("ANVIL DAMP", like="ANVIL 2", damp=65),                                                            # C#
    art("ANVIL TAP", vr(AN + "Anvil_Hit3", [1, 2, 3], [1], "_Mid.wav"), most=0.5, group="anvil"),          # D
    art("CRATE SLAP", [[CJ + "Cajon_hit3_p_rr1.wav", CJ + "Cajon_hit3_p_rr2.wav"],
                       [CJ + "Cajon_hit3_mp_rr1.wav", CJ + "Cajon_hit3_mp_rr2.wav"],
                       [CJ + "Cajon_hit3_f_rr1.wav", CJ + "Cajon_hit3_f_rr2.wav"]], most=0.35, group="cajon"),  # D#
    art("CRATE", [[CJ + "Cajon_hit1_mp_rr1.wav", CJ + "Cajon_hit1_mp_rr2.wav"],
                  [CJ + "Cajon_hit1_f_rr1.wav", CJ + "Cajon_hit1_f_rr2.wav"],
                  [CJ + "Cajon_hit1_fff_rr1.wav", CJ + "Cajon_hit1_fff_rr2.wav"]], most=0.45, group="cajon"),  # E
    art("CRATE KNOCK", [[CJ + "Cajon_hit2_pp_rr1.wav", CJ + "Cajon_hit2_pp_rr2.wav"],
                        [CJ + "Cajon_hit2_mp_rr1.wav", CJ + "Cajon_hit2_mp_rr2.wav"],
                        [CJ + "Cajon_hit2_f_rr1.wav", CJ + "Cajon_hit2_f_rr2.wav"]], most=0.4, group="cajon"),  # F
    art("SPRING", [[I + "Flexatone/flexatone_slap1.wav", I + "Flexatone/flexatone_slap2.wav"]], most=0.8, fade_ms=250),  # F#
    art("BOWED BRAKE", [[BD + "BrakeDrum1_Bowed_rr2_Mid.wav"]], most=2.0, fade_ms=500, measure="all", held=1),  # G
    art("BRAKE DOWN", like="BRAKE DRUM", cents=-500),                                                      # G#
    art("ANVIL UP", like="ANVIL TAP", cents=500),                                                          # A
    art("BOWED BACK", like="BOWED BRAKE", reverse=1, held=1),                                              # A#
    art("ANVIL BACK", like="ANVIL", reverse=1),                                                            # B
    gesture("CRATE DOUBLE", [("CRATE", 0, 0, 0), ("CRATE SLAP", 24, -2, 0)]),                           # C
    gesture("ANVIL DOUBLE", [("ANVIL TAP", 0, 0, 0), ("ANVIL TAP", 12, -6, 0)]),                        # C#
    gesture("BRAKE FLAM", [("BRAKE DRUM", "0ms", -10, 0), ("BRAKE DRUM", "22ms", 0, 0)]),               # D
    gesture("JUNK PAIR", [("PIPE", 0, -2, 0), ("ANVIL TAP", 24, -4, 0), ("CRATE KNOCK", 36, -3, 0)]),  # D#
    None,                                                                                                   # E
])

KEY_NAMES = ["F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"] * 2


def c_name(s):
    return "".join(ch if ch.isalnum() else "_" for ch in s).upper()


def fnr_sum(data):
    h, n = 0x464E524C, len(data)
    for i in range(0, n, 2):
        w = data[i] | (data[i + 1] << 8 if i + 1 < n else 0)
        h = ((((h << 5) | (h >> 27)) & 0xFFFFFFFF) ^ w) + 0x9E3779B9 & 0xFFFFFFFF
    return h


def chunk_files(sample_id, name, pcm):
    """FUNERAL's .fnr format (funeral_factory.h; REEL's writer): a 64-byte header, at most 32,768 bytes of mono 16-bit
    PCM a file."""
    import struct
    frames, per = len(pcm) // 2, PAYLOAD_MOST // 2
    chunks = (frames + per - 1) // per
    files = []
    for k in range(chunks):
        payload = pcm[2 * k * per:2 * (k + 1) * per]
        head = struct.pack("<4sHHHHHHIIIIII16s", b"FNRL", 1, 64, sample_id, k, chunks, 1, FNR_RATE, frames, k * per, per,
                           len(payload), fnr_sum(payload), name[:15].encode("ascii"))
        head += struct.pack("<II", fnr_sum(head), 0)
        files.append(("s%02d_%02d.fnr" % (sample_id, k), head + payload))
    return files


def run_prep(prep, job):
    cmd = [prep, "build", job["src"], job["out"]] + ["%s=%s" % kv for kv in job["args"].items()]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("prep failed: %s\n%s" % (" ".join(cmd), r.stderr))
    return json.loads(r.stdout)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", required=True, help="the VCSL folder (its repository's root)")
    ap.add_argument("--prep", required=True, help="the built trinket_prep")
    ap.add_argument("--out", required=True, help="where the banks go (outside the repository)")
    ap.add_argument("--header", default=os.path.join(os.path.dirname(__file__), "..", "trinket_map.h"))
    ap.add_argument("--sources", default=os.path.join(os.path.dirname(__file__), "..", "SOURCES.md"))
    args = ap.parse_args()
    os.makedirs(os.path.join(args.out, "zones"), exist_ok=True)

    # every recording a category plays becomes one zone; jobs first
    jobs, cats = [], []
    for ci, cname in enumerate(CATEGORIES):
        spec = LIB[cname]
        keys = spec["keys"]
        assert len(keys) == 24, (cname, len(keys))
        arts, by_name = [], {}
        for k, a in enumerate(keys):
            if a is None:
                continue
            assert a["name"] not in by_name, a["name"]
            assert len(a["name"]) <= 16, a["name"]
            a = dict(a, key=k)
            by_name[a["name"]] = len(arts)
            arts.append(a)
        zones = []
        for a in arts:
            if not a["layers"]:
                continue
            a["zone_layers"] = []
            for layer in a["layers"]:
                ids = []
                for f in layer:
                    jargs = {"rate": a.get("rate", spec["rate"]), "most": a.get("most", a.get("length", 1.0))}
                    for k2, k3 in (("fade_ms", "fade_ms"), ("start", "from"), ("length", "len"), ("tail_db", "tail_db")):
                        if k2 in a:
                            jargs[k3] = a[k2]
                    zi = len(zones)
                    out = os.path.join(args.out, "zones", "%s_%03d.raw" % (cname.lower(), zi))
                    z = {"src": os.path.join(args.source, f), "rel": f, "out": out, "args": jargs, "art": a["name"],
                         "group": a.get("group", a["name"]), "measure": a.get("measure", "k200")}
                    zones.append(z)
                    jobs.append(z)
                    ids.append(zi)
                a["zone_layers"].append(ids)
        cats.append({"name": cname, "arts": arts, "by_name": by_name, "zones": zones})

    with concurrent.futures.ThreadPoolExecutor(8) as ex:
        results = list(ex.map(lambda j: run_prep(args.prep, j), jobs))
    for j, r in zip(jobs, results):
        j["built"] = r

    # loudness. A group is one instrument recorded in one session (open and muted strokes, its layers): its loudest
    # articulation is brought to the target and the others halfway there from their recorded level (the strokes keep
    # their order, without the extremes); velocity layers keep their recorded dynamics; the takes of one layer are
    # brought halfway to their mean (round robin varies the sound more than the level).
    report = []
    def measure(z):
        return z["built"]["kall" if z["measure"] == "all" else "k200"]
    for c in cats:
        groups = {}
        for z in c["zones"]:
            groups.setdefault(z["group"], []).append(z)
        for g, zs in groups.items():
            by_art = {}
            for z in zs:
                by_art.setdefault(z["art"], []).append(z)
            art_top = {}
            for an, azs in by_art.items():
                a = c["arts"][c["by_name"][an]]
                top = set(a["zone_layers"][-1])
                art_top[an] = max(measure(c["zones"][i]) for i in top)
            ref = max(art_top.values())
            for z in zs:
                z["gain_db"] = TARGET_K200 - ref - 0.5 * (art_top[z["art"]] - ref)
            for an, azs in by_art.items():
                a = c["arts"][c["by_name"][an]]
                for ids in a["zone_layers"]:
                    if len(ids) > 1:
                        mean = sum(measure(c["zones"][i]) for i in ids) / len(ids)
                        for i in ids:
                            c["zones"][i]["gain_db"] -= 0.5 * (measure(c["zones"][i]) - mean)
            # every zone plays at -norm_db + gain; its peak is then -0.5 + that
            worst = max(-0.5 + z["gain_db"] - z["built"]["norm_db"] for z in zs)
            capped = 0.0
            if worst > PEAK_MOST_DB:
                capped = worst - PEAK_MOST_DB
                for z in zs:
                    z["gain_db"] -= capped
            for z in zs:
                z["level_db"] = z["gain_db"] - z["built"]["norm_db"]
        # each zone against its articulation's loudest layer (the mean of its takes), for DYNAMICS
        for a in c["arts"]:
            if not a.get("zone_layers"):
                continue
            top = a["zone_layers"][-1]
            ref = sum(c["zones"][i]["level_db"] for i in top) / len(top)
            for ids in a["zone_layers"]:
                for i in ids:
                    c["zones"][i]["rel_db"] = min(0.0, c["zones"][i]["level_db"] - ref)
            report.append((c["name"], g, round(ref, 1), round(capped, 1)))

    # banks: each category's zones in order, in banks of at most BANK_FRAMES (FUNERAL's loader takes one sample of at
    # most that), each bank starting with two silent frames and each zone followed by two (reverse reads back, the
    # interpolation reads one ahead). Every bank is one sample of the loader: chunk files sNN_CC.fnr, NN its id.
    total = {}
    next_id = FIRST_ID
    folder = os.path.join(args.out, "trinket")       # the pack's folder on the unit (user/pf/trinket/)
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old.endswith(".fnr"):
            os.unlink(os.path.join(folder, old))
    for c in cats:
        banks = [[]]
        frames = 2
        for z in c["zones"]:
            data = open(z["out"], "rb").read()
            z["frames"] = len(data) // 2
            if frames + z["frames"] + 2 > BANK_FRAMES:
                banks.append([])
                frames = 2
            z["bank"] = len(banks) - 1
            z["offset"] = frames
            banks[-1].append(data)
            frames += z["frames"] + 2
        c["first_id"] = next_id
        c["bank_frames"] = []
        c["bytes"] = STAGING_BYTES
        for b, datas in enumerate(banks):
            pcm = b"\0\0\0\0" + b"".join(d + b"\0\0\0\0" for d in datas)
            open(os.path.join(args.out, "%s_b%d.raw" % (c["name"].lower(), b)), "wb").write(pcm)
            for name, data in chunk_files(next_id, "trinket %s %d" % (c["name"].lower(), b), pcm):
                open(os.path.join(folder, name), "wb").write(data)
            c["bank_frames"].append(len(pcm) // 2)
            c["bytes"] += (len(pcm) + LINE - 1) // LINE * LINE
            next_id += 1
        assert next_id - 1 <= 63
        total[c["name"]] = c["bytes"]
        if c["bytes"] > SLOT_BYTES:
            print("%s: %d bytes with the staging, over the slot (%d)" % (c["name"], c["bytes"], SLOT_BYTES), file=sys.stderr)

    write_header(args.header, cats)
    write_sources(args.sources, cats)
    json.dump({"categories": {c["name"]: {"bytes": c["bytes"], "zones": len(c["zones"]), "articulations": len(c["arts"])}
                              for c in cats}, "groups": report}, open(os.path.join(args.out, "bank.json"), "w"), indent=1)
    for c in cats:
        print("%-7s %2d articulations, %3d zones, %9d bytes (%4.1f s)" % (
            c["name"], len(c["arts"]), len(c["zones"]), c["bytes"],
            sum(z["built"]["ms"] for z in c["zones"]) / 1000))
    print("largest category: %d bytes; all: %d bytes" % (max(total.values()), sum(total.values())))
    for r in report:
        if r[3] > 0:
            print("  %s %s: held %.1f dB under the target (its peak)" % (r[0], r[1], r[3]))


STRETCH_ALSO = {"GUIRO LONG", "GUIRO FAST", "GUIRO SWEEP", "VIBRASLAP", "RATCHET", "COW LOW DOUBLE", "TAMB SHAKE",
                "TAMB SHAKE 2", "SHAKER UP", "SHAKER DOWN", "CABASA TWIST"}     # recorded performances beyond the held ones


def stretchy(c, a):
    """Whether STRETCH applies to an articulation's recording: held or in STRETCH_ALSO, or like such a one."""
    if a.get("held") or a["name"] in STRETCH_ALSO:
        return True
    if a.get("like"):
        return stretchy(c, c["arts"][c["by_name"][a["like"]]])
    return False


def q(v, lo, hi):
    v = int(round(v))
    assert lo <= v <= hi, (v, lo, hi)
    return v


def write_header(path, cats):
    L = ["// TRINKET's library, written by tools/trinket_library.py: do not edit by hand.",
         "//",
         "// Eight categories; one is in memory at a time (its bank: zones one after another, 16-bit mono, each followed",
         "// by two silent frames). A key plays an articulation: velocity layers of round-robin takes (zones), or a",
         "// gesture (steps of the category's articulations in time). Every recording is from VCSL (CC0 1.0): SOURCES.md.",
         "",
         "#ifndef TRINKET_MAP_H",
         "#define TRINKET_MAP_H",
         "",
         "enum { TK_CATEGORIES = %d, TK_KEYS = 24, TK_LAYERS_MOST = 4, TK_SLOT_BYTES = %d, TK_STAGING = %d, TK_BANKS_MOST = %d,"
         % (len(cats), SLOT_BYTES, STAGING_BYTES, max(len(c["bank_frames"]) for c in cats)),
         "       TK_FIRST_ID = %d, TK_BANK_FRAMES_MOST = %d, TK_FILES = %d };" % (FIRST_ID, BANK_FRAMES, sum(
             (f * 2 + PAYLOAD_MOST - 1) // PAYLOAD_MOST for c in cats for f in c["bank_frames"])),
         "enum { TK_HELD = 1, TK_REVERSE = 2, TK_STRETCHY = 4 };",
         "",
         "// bank, offset and frames within the category's banks; inc: the zone's rate / 88,200 (Q24); level: Q12 (1 = 4096)",
         "// rel: its level against its articulation's loudest layer (dB x 16, 0 or below; DYNAMICS scales it)",
         "struct TkZone { unsigned offset, frames, inc_q24; unsigned short level_q12; short rel_db16; unsigned bank; };",
         "// first: the category's first zone of its layer, count its takes; a gesture has no layers",
         "struct TkArt { unsigned short first[4]; unsigned char count[4]; unsigned char layers, flags, damp, gesture;",
         "               short cents; unsigned short gain_q12; };",
         "// at: 96ths of a beat, or (TK_AT_MS set) milliseconds; gain Q12; art: the category's articulation",
         "enum { TK_AT_MS = 0x8000 };",
         "struct TkStep { unsigned char art, pad; unsigned short at; unsigned short gain_q12; short cents; };",
         "struct TkGesture { unsigned char first, count; };",
         "// a category's banks: the loader's ids first_id to first_id + banks - 1, each bank_frames[b] frames; bytes: its",
         "// place in the slot, the staging included",
         "struct TkCategory { const TkZone* zones; unsigned zone_count; const TkArt* arts; unsigned art_count;",
         "                   const TkStep* steps; const TkGesture* gestures; signed char keys[TK_KEYS]; unsigned bytes;",
         "                   unsigned first_id, banks; unsigned bank_frames[TK_BANKS_MOST]; };",
         ""]
    ART_STEPS_MOST = 0
    for c in cats:
        n = c["name"].lower()
        L.append("// ---------------------------------------------------------------- %s" % c["name"])
        L.append("static const TkZone TK_%s_ZONES[%d] = {" % (c["name"], len(c["zones"])))
        for i, z in enumerate(c["zones"]):
            rate = z["built"]["rate"]
            inc = q(rate / ENGINE_RATE * (1 << 24), 1, 1 << 24)
            lvl = q(4096 * 10 ** (z["level_db"] / 20), 1, 65535)
            L.append("    {%d, %d, %d, %d, %d, %d},   // %d %s: %s" % (z["offset"], z["frames"], inc, lvl,
                                                                 q(16 * z.get("rel_db", 0.0), -1600, 0), z["bank"], i, z["art"],
                                                                 os.path.basename(z["rel"])))
        L.append("};")
        steps, gestures = [], []
        art_lines = []
        for a in c["arts"]:
            src = a
            if a.get("like"):
                src = c["arts"][c["by_name"][a["like"]]]
            first, count = [0] * 4, [0] * 4
            layers = 0
            if src.get("zone_layers"):
                layers = len(src["zone_layers"])
                assert layers <= 4
                for li, ids in enumerate(src["zone_layers"]):
                    first[li], count[li] = ids[0], len(ids)
                    assert ids == list(range(ids[0], ids[0] + len(ids)))
            g = 0
            if a.get("steps"):
                assert len(a["steps"]) <= 6, (a["name"], "more steps than a voice sounds heads (TK_SOUNDING_MOST)")
                gi = len(gestures)
                gestures.append((len(steps), len(a["steps"])))
                for (an, at, gdb, cents) in a["steps"]:
                    ai = c["by_name"][an]
                    assert not c["arts"][ai].get("steps"), (a["name"], an)
                    if isinstance(at, str):
                        atv = q(float(at[:-2]), 0, 2000) | 0x8000
                    else:
                        atv = q(at, 0, 960)
                    steps.append((ai, atv, q(4096 * 10 ** (gdb / 20), 1, 65535), cents, an))
                g = gi + 1
            flags = (1 if a.get("held") else 0) | (2 if a.get("reverse") else 0) | (4 if stretchy(c, a) else 0)
            art_lines.append("    {{%d, %d, %d, %d}, {%d, %d, %d, %d}, %d, %d, %d, %d, %d, %d},   // %s %s" % (
                tuple(first) + tuple(count) + (layers, flags, q(a.get("damp", 0), 0, 100), g, q(a.get("cents", 0), -2400, 2400),
                                               q(4096 * 10 ** (a.get("gain_db", 0) / 20), 1, 65535), KEY_NAMES[a["key"]] + ("" if a["key"] < 12 else "'"),
                                               a["name"])))
        L.append("static const TkArt TK_%s_ARTS[%d] = {" % (c["name"], len(c["arts"])))
        L += art_lines
        L.append("};")
        if steps:
            L.append("static const TkStep TK_%s_STEPS[%d] = {" % (c["name"], len(steps)))
            for s in steps:
                L.append("    {%d, 0, %d, %d, %d},   // %s" % (s[0], s[1], s[2], s[3], s[4]))
            L.append("};")
            L.append("static const TkGesture TK_%s_GESTURES[%d] = {%s};" % (
                c["name"], len(gestures), ", ".join("{%d, %d}" % gg for gg in gestures)))
        c["has_steps"] = bool(steps)
        keys = [-1] * 24
        for i, a in enumerate(c["arts"]):
            keys[a["key"]] = i
        c["keys"] = keys
        L.append("")
    L.append("static const TkCategory TK_CATEGORY[TK_CATEGORIES] = {")
    for c in cats:
        s = "TK_%s_STEPS, TK_%s_GESTURES" % (c["name"], c["name"]) if c["has_steps"] else "0, 0"
        bf = c["bank_frames"] + [0] * (max(len(x["bank_frames"]) for x in cats) - len(c["bank_frames"]))
        L.append("    {TK_%s_ZONES, %d, TK_%s_ARTS, %d, %s, {%s}, %d, %d, %d, {%s}}," % (
            c["name"], len(c["zones"]), c["name"], len(c["arts"]), s, ", ".join(str(k) for k in c["keys"]), c["bytes"],
            c["first_id"], len(c["bank_frames"]), ", ".join(str(f) for f in bf)))
    L.append("};")
    L.append("")
    L.append("static const char* const TK_CATEGORY_NAME[TK_CATEGORIES] = {%s};" % ", ".join('"%s"' % c["name"] for c in cats))
    for c in cats:
        L.append("static const char* const TK_%s_NAMES[%d] = {%s};" % (c["name"], len(c["arts"]), ", ".join(
            '"%s"' % a["name"] for a in c["arts"])))
    L.append("static const char* const* const TK_ART_NAMES[TK_CATEGORIES] = {%s};" % ", ".join(
        "TK_%s_NAMES" % c["name"] for c in cats))
    L.append("")
    L.append("#endif")
    open(path, "w").write("\n".join(L) + "\n")


def write_sources(path, cats):
    L = ["# TRINKET: sources", "",
         "Every recording TRINKET plays is from the **Versilian Community Sample Library (VCSL)** by Versilian Studios LLC,",
         "released under **CC0 1.0 Universal** (public domain dedication), at commit `%s` of" % VCSL_COMMIT,
         "<https://github.com/sgossner/VCSL>. No other source is used: no commercial sample pack and nothing taken from",
         "a released recording.", "",
         "**Preparation, for every file** (`examples/trinket/tools/trinket_prep.cpp`): the two microphones summed after lining them up",
         "(within 10 ms), or the louder one alone when they are too unlike to sum without combing; a 25 Hz second-order",
         "high-pass run forwards and backwards (DC and rumble, no phase shift at the attack); a digital dropout of the",
         "recorder's (a stretch held near zero under continuing sound; three recordings have one) bridged with the sound",
         "just before it, crossfaded at equal power over 1.5 ms; started 1.5 ms before the",
         "onset with a 0.5 ms fade in; ended where it falls 54 dB under its peak, or at the length below, with a",
         "cos² fade; resampled to the bank's rate (a windowed sinc); peak-normalised to -0.5 dBFS in the bank, and the",
         "engine's level puts back the recording's own level, its group's loudest layer brought to a common loudness",
         "(K-weighted, first 200 ms; whole sound for rolls and sweeps). Velocity layers keep their recorded dynamics;",
         "an instrument's other strokes come halfway to its loudest, and a layer's takes halfway to their mean.", "",
         "| Category | Articulation | Layer.take | Original file | Rate | Length | Notes |",
         "| --- | --- | --- | --- | --- | --- | --- |"]
    for c in cats:
        for a in c["arts"]:
            if not a.get("zone_layers"):
                continue
            for li, ids in enumerate(a["zone_layers"]):
                for ti, zi in enumerate(ids):
                    z = c["zones"][zi]
                    notes = []
                    if "start" in a:
                        notes.append("region from %.1f s" % a["start"])
                    lag = z["built"].get("lag", 0)
                    if abs(lag) == 1000:
                        notes.append("%s microphone alone" % ("left" if lag > 0 else "right"))
                    for at, ms in z["built"].get("repaired", []):
                        notes.append("a %.0f ms digital dropout of the recording at %.3f s bridged" % (ms, at / 1000))
                    url = VCSL_URL + z["rel"].replace(" ", "%20").replace("#", "%23").replace(",", "%2C")
                    L.append("| %s | %s | %d.%d | [%s](%s) | %d | %.0f ms | %s |" % (
                        c["name"], a["name"], li + 1, ti + 1, os.path.basename(z["rel"]), url, z["built"]["rate"],
                        z["built"]["ms"], "; ".join(notes)))
    L += ["", "Author: Versilian Studios LLC (Samuel Gossner) and the VCSL contributors. Licence: CC0 1.0",
          "(<https://creativecommons.org/publicdomain/zero/1.0/>); the licence text ships with VCSL.", "",
          "Articulations not listed here reuse another's recordings: damped (the engine's own damping), transposed,",
          "reversed (played backwards at run time) or gestures (several of the category's articulations in time)."]
    open(path, "w").write("\n".join(L) + "\n")


if __name__ == "__main__":
    main()
