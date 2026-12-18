// TRINKET's library, written by tools/trinket_library.py: do not edit by hand.
//
// Eight categories; one is in memory at a time (its bank: zones one after another, 16-bit mono, each followed
// by two silent frames). A key plays an articulation: velocity layers of round-robin takes (zones), or a
// gesture (steps of the category's articulations in time). Every recording is from VCSL (CC0 1.0): SOURCES.md.

#ifndef TRINKET_MAP_H
#define TRINKET_MAP_H

enum { TK_CATEGORIES = 8, TK_KEYS = 24, TK_LAYERS_MOST = 4, TK_SLOT_BYTES = 2097152, TK_STAGING = 32896, TK_BANKS_MOST = 2,
       TK_FIRST_ID = 1, TK_BANK_FRAMES_MOST = 529200, TK_FILES = 415 };
enum { TK_HELD = 1, TK_REVERSE = 2, TK_STRETCHY = 4 };

// bank, offset and frames within the category's banks; inc: the zone's rate / 88,200 (Q24); level: Q12 (1 = 4096)
// rel: its level against its articulation's loudest layer (dB x 16, 0 or below; DYNAMICS scales it)
struct TkZone { unsigned offset, frames, inc_q24; unsigned short level_q12; short rel_db16; unsigned bank; };
// first: the category's first zone of its layer, count its takes; a gesture has no layers
struct TkArt { unsigned short first[4]; unsigned char count[4]; unsigned char layers, flags, damp, gesture;
               short cents; unsigned short gain_q12; };
// at: 96ths of a beat, or (TK_AT_MS set) milliseconds; gain Q12; art: the category's articulation
enum { TK_AT_MS = 0x8000 };
struct TkStep { unsigned char art, pad; unsigned short at; unsigned short gain_q12; short cents; };
struct TkGesture { unsigned char first, count; };
// a category's banks: the loader's ids first_id to first_id + banks - 1, each bank_frames[b] frames; bytes: its
// place in the slot, the staging included
struct TkCategory { const TkZone* zones; unsigned zone_count; const TkArt* arts; unsigned art_count;
                   const TkStep* steps; const TkGesture* gestures; signed char keys[TK_KEYS]; unsigned bytes;
                   unsigned first_id, banks; unsigned bank_frames[TK_BANKS_MOST]; };

// ---------------------------------------------------------------- CHIME
static const TkZone TK_CHIME_ZONES[12] = {
    {2, 51200, 6086972, 950, 0, 0},   // 0 CHIME C: BellTree_Hit_C5_rr1_Mid.wav
    {51204, 51200, 6086972, 1337, 0, 0},   // 1 CHIME D: BellTree_Hit_D5_rr1_Mid.wav
    {102406, 51200, 6086972, 1243, 0, 0},   // 2 CHIME E: BellTree_Hit_E5_rr1_Mid.wav
    {153608, 51200, 6086972, 886, 0, 0},   // 3 CHIME F#: BellTree_Hit_F#5_rr1_Mid.wav
    {204810, 51200, 6086972, 955, 0, 0},   // 4 CHIME G#: BellTree_Hit_G#5_rr1_Mid.wav
    {256012, 51200, 6086972, 852, 0, 0},   // 5 CHIME A#: BellTree_Hit_A#5_rr1_Mid.wav
    {307214, 83200, 6086972, 1508, 0, 0},   // 6 BELL TREE DOWN: BellTree_Stroke_3_Mid.wav
    {390416, 83200, 6086972, 2186, 0, 0},   // 7 BELL TREE: BellTree_Stroke_6_Mid.wav
    {2, 128000, 6086972, 1409, 0, 1},   // 8 SWEEP DOWN: windchimes_desc1.wav
    {128004, 102400, 6086972, 1381, 0, 1},   // 9 SWEEP UP: windchimes_asc1.wav
    {230406, 51200, 6086972, 1441, 0, 1},   // 10 SWEEP FAST: windchimes_fastAsc1.wav
    {281608, 83170, 6086972, 1455, 0, 1},   // 11 SHIMMER: windchimes_random.wav
};
static const TkArt TK_CHIME_ARTS[24] = {
    {{0, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F CHIME C
    {{0, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 55, 0, 0, 4096},   // F# CHIME C SHORT
    {{1, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // G CHIME D
    {{1, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 55, 0, 0, 4096},   // G# CHIME D SHORT
    {{2, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A CHIME E
    {{2, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 55, 0, 0, 4096},   // A# CHIME E SHORT
    {{3, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // B CHIME F#
    {{4, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // C CHIME G#
    {{4, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 55, 0, 0, 4096},   // C# CHIME G# SHORT
    {{5, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // D CHIME A#
    {{6, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 3254},   // D# BELL TREE DOWN
    {{7, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 2584},   // E BELL TREE
    {{8, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // F' SWEEP DOWN
    {{8, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // F#' SWEEP DOWN REV
    {{9, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // G' SWEEP UP
    {{9, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // G#' SWEEP UP REV
    {{10, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A' SWEEP FAST
    {{10, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // A#' SWEEP FAST REV
    {{11, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // B' SHIMMER
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' CASCADE DOWN
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' CASCADE UP
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' TWINKLE
    {{7, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // D#' BELL TREE REV
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // E' SWEEP + CHIME
};
static const TkStep TK_CHIME_STEPS[18] = {
    {9, 0, 32768, 4096, 0},   // CHIME A#
    {7, 0, 32823, 3254, 0},   // CHIME G#
    {6, 0, 32873, 2900, 0},   // CHIME F#
    {4, 0, 32928, 2303, 0},   // CHIME E
    {2, 0, 32988, 2053, 0},   // CHIME D
    {0, 0, 33058, 1631, 0},   // CHIME C
    {0, 0, 32768, 1631, 0},   // CHIME C
    {2, 0, 32828, 2053, 0},   // CHIME D
    {4, 0, 32883, 2303, 0},   // CHIME E
    {6, 0, 32933, 2900, 0},   // CHIME F#
    {7, 0, 32978, 3254, 0},   // CHIME G#
    {9, 0, 33018, 4096, 0},   // CHIME A#
    {7, 0, 0, 3254, 0},   // CHIME G#
    {4, 0, 12, 2053, 0},   // CHIME E
    {9, 0, 24, 2584, 0},   // CHIME A#
    {6, 0, 36, 1631, 0},   // CHIME F#
    {12, 0, 0, 4096, 0},   // SWEEP DOWN
    {0, 0, 96, 2584, 0},   // CHIME C
};
static const TkGesture TK_CHIME_GESTURES[4] = {{0, 6}, {6, 6}, {12, 4}, {16, 2}};

// ---------------------------------------------------------------- BLOCK
static const TkZone TK_BLOCK_ZONES[32] = {
    {2, 15150, 8388608, 119, -419, 0},   // 0 WOOD HIGH: wood_click_pp_rr1.wav
    {15154, 15241, 8388608, 106, -436, 0},   // 1 WOOD HIGH: wood_click_pp_rr2.wav
    {30397, 12366, 8388608, 143, -395, 0},   // 2 WOOD HIGH: wood_click_pp_rr3.wav
    {42765, 15434, 8388608, 289, -297, 0},   // 3 WOOD HIGH: wood_click_mp.wav
    {58201, 15180, 8388608, 1168, -103, 0},   // 4 WOOD HIGH: wood_click_f_rr1.wav
    {73383, 15268, 8388608, 1104, -110, 0},   // 5 WOOD HIGH: wood_click_f_rr2.wav
    {88653, 15434, 8388608, 2443, 0, 0},   // 6 WOOD HIGH: wood_click_ff.wav
    {104089, 16340, 8388608, 1162, -77, 0},   // 7 WOOD LOW: wood_click3_vl1.wav
    {120431, 17266, 8388608, 2019, 0, 0},   // 8 WOOD LOW: wood_click3_vl2.wav
    {137699, 19845, 8388608, 167, -390, 0},   // 9 CLAVES: Claves1_Hit_v1_rr1_Mid.wav
    {157546, 19845, 8388608, 877, -159, 0},   // 10 CLAVES: Claves1_Hit_v2_rr1_Mid.wav
    {177393, 19845, 8388608, 2757, 0, 0},   // 11 CLAVES: Claves1_Hit_v3_rr1_Mid.wav
    {197240, 17640, 8388608, 231, -312, 0},   // 12 CLAVES 2: Claves2_Hit_v1_rr1_Mid.wav
    {214882, 17640, 8388608, 1424, -59, 0},   // 13 CLAVES 2: Claves2_Hit_v2_rr1_Mid.wav
    {232524, 17640, 8388608, 2170, 0, 0},   // 14 CLAVES 2: Claves2_Hit_v3_rr1_Mid.wav
    {250166, 13230, 8388608, 728, -181, 0},   // 15 STICKS: claves_mp.wav
    {263398, 13230, 8388608, 1152, -117, 0},   // 16 STICKS: claves_mf.wav
    {276630, 13230, 8388608, 780, -171, 0},   // 17 STICKS: claves_mf_2.wav
    {289862, 13230, 8388608, 800, -168, 0},   // 18 STICKS: claves_mf_3.wav
    {303094, 13200, 8388608, 2676, 0, 0},   // 19 STICKS: claves_ff.wav
    {316296, 30869, 8388608, 359, -202, 0},   // 20 LOG HIGH: LogDrumHi_MedM_v1_rr1_Sum.wav
    {347167, 30869, 8388608, 639, -122, 0},   // 21 LOG HIGH: LogDrumHi_MedM_v2_rr1_Sum.wav
    {378038, 30869, 8388608, 1538, 0, 0},   // 22 LOG HIGH: LogDrumHi_MedM_v3_rr1_Sum.wav
    {408909, 26460, 8388608, 438, -180, 0},   // 23 LOG LOW: LogDrumLo_MedM_v1_rr1_Sum.wav
    {435371, 26460, 8388608, 963, -70, 0},   // 24 LOG LOW: LogDrumLo_MedM_v2_rr1_Sum.wav
    {461833, 26460, 8388608, 1594, 0, 0},   // 25 LOG LOW: LogDrumLo_MedM_v3_rr1_Sum.wav
    {488295, 15108, 8388608, 2864, 0, 0},   // 26 WOOD HOLLOW: wood_click2_mp.wav
    {503405, 6143, 8388608, 489, -271, 0},   // 27 SLAPSTICK: slapstick_quiet_rr1.wav
    {509550, 11840, 8388608, 473, -276, 0},   // 28 SLAPSTICK: slapstick_quiet_rr2.wav
    {2, 13230, 8388608, 3364, -3, 1},   // 29 SLAPSTICK: slapstick_rr1.wav
    {13234, 12823, 8388608, 3526, 0, 1},   // 30 SLAPSTICK: slapstick_rr2.wav
    {26059, 13230, 8388608, 3439, 0, 1},   // 31 SLAPSTICK: slapstick_rr3.wav
};
static const TkArt TK_BLOCK_ARTS[24] = {
    {{0, 3, 4, 6}, {3, 1, 2, 1}, 4, 0, 0, 0, 0, 4096},   // F WOOD HIGH
    {{0, 3, 4, 6}, {3, 1, 2, 1}, 4, 0, 70, 0, 0, 4096},   // F# WOOD HIGH MUTE
    {{7, 8, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G WOOD LOW
    {{7, 8, 0, 0}, {1, 1, 0, 0}, 2, 0, 70, 0, 0, 4096},   // G# WOOD LOW MUTE
    {{9, 10, 11, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // A CLAVES
    {{12, 13, 14, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // A# CLAVES 2
    {{15, 16, 19, 0}, {1, 3, 1, 0}, 3, 0, 0, 0, 0, 4096},   // B STICKS
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // C LOG HIGH
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 65, 0, 0, 4096},   // C# LOG HIGH MUTE
    {{23, 24, 25, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // D LOG LOW
    {{23, 24, 25, 0}, {1, 1, 1, 0}, 3, 0, 65, 0, 0, 4096},   // D# LOG LOW MUTE
    {{26, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // E WOOD HOLLOW
    {{27, 29, 0, 0}, {2, 3, 0, 0}, 2, 0, 0, 0, 0, 2900},   // F' SLAPSTICK
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, -700, 4096},   // F#' TEMPLE 1
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, -400, 4096},   // G' TEMPLE 2
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, -200, 4096},   // G#' TEMPLE 3
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 100, 4096},   // A' TEMPLE 4
    {{20, 21, 22, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 300, 4096},   // A#' TEMPLE 5
    {{0, 3, 4, 6}, {3, 1, 2, 1}, 4, 0, 0, 0, 500, 4096},   // B' WOOD PICCOLO
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' WOOD DOUBLE
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' CLAVES FLAM
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' LOG PAIR
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // D#' WOOD TRIPLET
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 5, 0, 4096},   // E' TEMPLE RUN
};
static const TkStep TK_BLOCK_STEPS[13] = {
    {0, 0, 0, 4096, 0},   // WOOD HIGH
    {0, 0, 12, 2303, 0},   // WOOD HIGH
    {4, 0, 32768, 1154, 0},   // CLAVES
    {4, 0, 32796, 4096, 0},   // CLAVES
    {9, 0, 0, 4096, 0},   // LOG LOW
    {7, 0, 24, 2900, 0},   // LOG HIGH
    {0, 0, 0, 4096, 0},   // WOOD HIGH
    {0, 0, 16, 2053, 0},   // WOOD HIGH
    {0, 0, 32, 2584, 0},   // WOOD HIGH
    {17, 0, 0, 2900, 0},   // TEMPLE 5
    {16, 0, 12, 2303, 0},   // TEMPLE 4
    {14, 0, 24, 2584, 0},   // TEMPLE 2
    {13, 0, 36, 4096, 0},   // TEMPLE 1
};
static const TkGesture TK_BLOCK_GESTURES[5] = {{0, 2}, {2, 2}, {4, 2}, {6, 3}, {9, 4}};

// ---------------------------------------------------------------- BELL
static const TkZone TK_BELL_ZONES[29] = {
    {2, 24255, 8388608, 337, -234, 0},   // 0 COWBELL: Cowbell1_Normal_v2_rr1_Mid.wav
    {24259, 23221, 8388608, 1815, 0, 0},   // 1 COWBELL: Cowbell1_Normal_v3_rr1_Mid.wav
    {47482, 19845, 8388608, 711, -144, 0},   // 2 COWBELL MUTE: Cowbell1_Muted_v2_rr1_Mid.wav
    {67329, 19845, 8388608, 1996, 0, 0},   // 3 COWBELL MUTE: Cowbell1_Muted_v3_rr1_Mid.wav
    {87176, 25995, 8388608, 307, -206, 0},   // 4 COWBELL OPEN: Cowbell1_Hit_v2_rr1_Mid.wav
    {113173, 26224, 8388608, 590, -115, 0},   // 5 COWBELL OPEN: Cowbell1_Hit_v3_rr1_Mid.wav
    {139399, 26437, 8388608, 1347, 0, 0},   // 6 COWBELL OPEN: Cowbell1_Hit_v4_rr1_Mid.wav
    {165838, 24255, 8388608, 531, -158, 0},   // 7 COW LOW: Cowbell2_Normal_v2_rr1_Mid.wav
    {190095, 20772, 8388608, 1660, 0, 0},   // 8 COW LOW: Cowbell2_Normal_v3_rr1_Mid.wav
    {210869, 19845, 8388608, 410, -218, 0},   // 9 COW LOW MUTE: Cowbell2_Muted_v2_rr1_Mid.wav
    {230716, 19845, 8388608, 1965, 0, 0},   // 10 COW LOW MUTE: Cowbell2_Muted_v3_rr1_Mid.wav
    {250563, 21909, 8388608, 793, -56, 0},   // 11 COW LOW DOUBLE: Cowbell2_Double_v2_rr1_Mid.wav
    {272474, 24107, 8388608, 1184, 0, 0},   // 12 COW LOW DOUBLE: Cowbell2_Double_v3_rr1_Mid.wav
    {296583, 28665, 8388608, 259, -307, 0},   // 13 AGOGO HIGH: Agogo_High_v1_rr1_Mid.wav
    {325250, 28665, 8388608, 837, -145, 0},   // 14 AGOGO HIGH: Agogo_High_v2_rr1_Mid.wav
    {353917, 27851, 8388608, 2369, 0, 0},   // 15 AGOGO HIGH: Agogo_High_v3_rr1_Mid.wav
    {381770, 39690, 8388608, 266, -211, 0},   // 16 AGOGO LOW: Agogo_Low_v1_rr1_Mid.wav
    {421462, 39690, 8388608, 1210, 0, 0},   // 17 AGOGO LOW: Agogo_Low_v2_rr1_Mid.wav
    {461154, 26460, 8388608, 1807, 0, 0},   // 18 OLD AGOGO: agogoBell3_f_1.wav
    {487616, 24586, 8388608, 1394, -29, 0},   // 19 OLD AGOGO: agogoBell3_f_2.wav
    {2, 22141, 8388608, 1563, -13, 1},   // 20 OLD AGOGO: agogoBell3_ff_1.wav
    {22145, 24215, 8388608, 1810, 0, 1},   // 21 OLD AGOGO: agogoBell3_ff_2.wav
    {46362, 26460, 8388608, 1799, 0, 1},   // 22 OLD AGOGO: agogoBell3_ff_3.wav
    {72824, 61739, 8388608, 976, 0, 1},   // 23 HAND BELL: HB_1.wav
    {134565, 38034, 8388608, 1652, 0, 1},   // 24 HAND BELL 2: HB_2.wav
    {172601, 61739, 8388608, 812, 0, 1},   // 25 HAND BELL 3: HB_3.wav
    {234342, 26460, 8388608, 1304, -52, 1},   // 26 OLD AGOGO 2: agogoBell2_mp_1.wav
    {260804, 26460, 8388608, 1550, -28, 1},   // 27 OLD AGOGO 2: agogoBell2_mp_2.wav
    {287266, 26460, 8388608, 1895, 0, 1},   // 28 OLD AGOGO 2: agogoBell2_mf_1.wav
};
static const TkArt TK_BELL_ARTS[23] = {
    {{0, 1, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F COWBELL
    {{2, 3, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F# COWBELL MUTE
    {{4, 5, 6, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // G COWBELL OPEN
    {{4, 5, 6, 0}, {1, 1, 1, 0}, 3, 0, 60, 0, 0, 4096},   // G# COW OPEN DAMP
    {{7, 8, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // A COW LOW
    {{9, 10, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // A# COW LOW MUTE
    {{11, 12, 0, 0}, {1, 1, 0, 0}, 2, 4, 0, 0, 0, 4096},   // B COW LOW DOUBLE
    {{13, 14, 15, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // C AGOGO HIGH
    {{13, 14, 15, 0}, {1, 1, 1, 0}, 3, 0, 60, 0, 0, 4096},   // C# AGOGO HIGH DAMP
    {{16, 17, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // D AGOGO LOW
    {{16, 17, 0, 0}, {1, 1, 0, 0}, 2, 0, 60, 0, 0, 4096},   // D# AGOGO LOW DAMP
    {{18, 20, 0, 0}, {2, 3, 0, 0}, 2, 0, 0, 0, 0, 4096},   // E OLD AGOGO
    {{23, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F' HAND BELL
    {{24, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F#' HAND BELL 2
    {{25, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // G' HAND BELL 3
    {{26, 28, 0, 0}, {2, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G#' OLD AGOGO 2
    {{0, 1, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, -500, 4096},   // A' COWBELL DOWN
    {{23, 0, 0, 0}, {1, 0, 0, 0}, 1, 0, 55, 0, 0, 4096},   // A#' HAND BELL DAMP
    {{0, 1, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 400, 4096},   // B' COWBELL UP
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' AGOGO PAIR
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' COWBELL FLAM
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' AGOGO FIGURE
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // D#' COWBELL CHOKE
};
static const TkStep TK_BELL_STEPS[10] = {
    {7, 0, 0, 4096, 0},   // AGOGO HIGH
    {9, 0, 24, 3254, 0},   // AGOGO LOW
    {0, 0, 32768, 1295, 0},   // COWBELL
    {0, 0, 32792, 4096, 0},   // COWBELL
    {9, 0, 0, 4096, 0},   // AGOGO LOW
    {7, 0, 24, 2584, 0},   // AGOGO HIGH
    {7, 0, 36, 1830, 0},   // AGOGO HIGH
    {9, 0, 48, 2900, 0},   // AGOGO LOW
    {2, 0, 0, 4096, 0},   // COWBELL OPEN
    {1, 0, 12, 2053, 0},   // COWBELL MUTE
};
static const TkGesture TK_BELL_GESTURES[4] = {{0, 2}, {2, 2}, {4, 4}, {8, 2}};

// ---------------------------------------------------------------- SHAKE
static const TkZone TK_SHAKE_ZONES[30] = {
    {2, 17640, 8388608, 1704, -1, 0},   // 0 SHAKER: LShaker_Hit_rr1_Mid.wav
    {17644, 17640, 8388608, 1727, 0, 0},   // 1 SHAKER: LShaker_Hit_rr2_Mid.wav
    {35286, 26460, 8388608, 642, -2, 0},   // 2 SHAKER UP: LShaker_Shake1U_rr1_Mid.wav
    {61748, 26460, 8388608, 657, 0, 0},   // 3 SHAKER UP: LShaker_Shake1U_rr4_Mid.wav
    {88210, 26460, 8388608, 780, -2, 0},   // 4 SHAKER DOWN: LShaker_Shake1D_rr2_Mid.wav
    {114672, 26460, 8388608, 805, 0, 0},   // 5 SHAKER DOWN: LShaker_Shake1D_rr3_Mid.wav
    {141134, 5060, 8388608, 406, -25, 0},   // 6 SMALL UP: Mid_ShakerDouble_Up_rr1.wav
    {146196, 6600, 8388608, 584, 0, 0},   // 7 SMALL UP: Mid_ShakerDouble_Up_rr2.wav
    {152798, 10780, 8388608, 1045, -8, 0},   // 8 SMALL DOWN: Mid_ShakerDouble_Down_rr1.wav
    {163580, 10560, 8388608, 1174, 0, 0},   // 9 SMALL DOWN: Mid_ShakerDouble_Down_rr2.wav
    {174142, 7260, 8388608, 1446, -9, 0},   // 10 TIGHT HIGH UP: Mid_ShakerHighFaster_Up_rr1.wav
    {181404, 5554, 8388608, 1635, 0, 0},   // 11 TIGHT HIGH UP: Mid_ShakerHighFaster_Up_rr2.wav
    {186960, 7480, 8388608, 825, 0, 0},   // 12 TIGHT HIGH DOWN: Mid_ShakerHighFaster_Down_rr1.wav
    {194442, 5280, 8388608, 676, -14, 0},   // 13 TIGHT HIGH DOWN: Mid_ShakerHighFaster_Down_rr2.wav
    {199724, 4620, 8388608, 1340, 0, 0},   // 14 TIGHT LOW UP: Mid_ShakerLowFaster_Up_rr1.wav
    {204346, 3079, 8388608, 1216, -7, 0},   // 15 TIGHT LOW UP: Mid_ShakerLowFaster_Up_rr2.wav
    {207427, 6615, 8388608, 897, -29, 0},   // 16 TIGHT LOW DOWN: Mid_ShakerLowFaster_Down_rr1.wav
    {214044, 4620, 8388608, 1366, 0, 0},   // 17 TIGHT LOW DOWN: Mid_ShakerLowFaster_Down_rr2.wav
    {218666, 22050, 8388608, 1023, -16, 0},   // 18 SHAKER SLAP: Mid_Shaker_Slap_rr1.wav
    {240718, 22050, 8388608, 1292, 0, 0},   // 19 SHAKER SLAP: Mid_Shaker_Slap_rr2.wav
    {262770, 7260, 8388608, 1672, -46, 0},   // 20 OLD SHAKE: shake1.wav
    {270032, 6820, 8388608, 3220, 0, 0},   // 21 OLD SHAKE: shake2.wav
    {276854, 15434, 8388608, 1782, -12, 0},   // 22 CABASA: Cabasa1_Hit_rr1_Mid.wav
    {292290, 15434, 8388608, 2112, 0, 0},   // 23 CABASA: Cabasa1_Hit_rr2_Mid.wav
    {307726, 26460, 8388608, 324, -175, 0},   // 24 CABASA TWIST: Cabasa1_Rub_v1_rr1_Mid.wav
    {334188, 26460, 8388608, 380, -153, 0},   // 25 CABASA TWIST: Cabasa1_Rub_v1_rr2_Mid.wav
    {360650, 23293, 8388608, 1129, -1, 0},   // 26 CABASA TWIST: Cabasa1_Rub_v2_rr1_Mid.wav
    {383945, 20105, 8388608, 1151, 0, 0},   // 27 CABASA TWIST: Cabasa1_Rub_v2_rr2_Mid.wav
    {404052, 105840, 8388608, 1642, 0, 0},   // 28 SHAKER ROLL: Mid_Shaker_Roll_Fast_rr1.wav
    {2, 105840, 8388608, 2874, 0, 1},   // 29 SHAKER ROLL 2: Mid_Shaker_Roll_Fast_rr2.wav
};
static const TkArt TK_SHAKE_ARTS[21] = {
    {{0, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F SHAKER
    {{2, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // F# SHAKER UP
    {{4, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // G SHAKER DOWN
    {{6, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // G# SMALL UP
    {{8, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A SMALL DOWN
    {{10, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A# TIGHT HIGH UP
    {{12, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // B TIGHT HIGH DOWN
    {{14, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // C TIGHT LOW UP
    {{16, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // C# TIGHT LOW DOWN
    {{18, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // D SHAKER SLAP
    {{20, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // D# OLD SHAKE
    {{22, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // E CABASA
    {{24, 26, 0, 0}, {2, 2, 0, 0}, 2, 4, 0, 0, 0, 4096},   // F' CABASA TWIST
    {{4, 0, 0, 0}, {2, 0, 0, 0}, 1, 6, 0, 0, 0, 4096},   // F#' SHAKER BACK
    {{24, 26, 0, 0}, {2, 2, 0, 0}, 2, 6, 0, 0, 0, 4096},   // G' CABASA BACK
    {{28, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A' SHAKER ROLL
    {{29, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A#' SHAKER ROLL 2
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' SHAKE 16THS
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' SHAKE BURST
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' SHAKE PICKUP
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // D#' CABASA BURST
};
static const TkStep TK_SHAKE_STEPS[14] = {
    {2, 0, 0, 4096, 0},   // SHAKER DOWN
    {5, 0, 24, 1830, 0},   // TIGHT HIGH UP
    {6, 0, 48, 2900, 0},   // TIGHT HIGH DOWN
    {5, 0, 72, 1631, 0},   // TIGHT HIGH UP
    {8, 0, 0, 1453, 0},   // TIGHT LOW DOWN
    {7, 0, 12, 1830, 0},   // TIGHT LOW UP
    {6, 0, 24, 2303, 0},   // TIGHT HIGH DOWN
    {0, 0, 36, 4096, 0},   // SHAKER
    {5, 0, 0, 1295, 0},   // TIGHT HIGH UP
    {6, 0, 8, 1631, 0},   // TIGHT HIGH DOWN
    {2, 0, 16, 4096, 0},   // SHAKER DOWN
    {11, 0, 0, 2053, 0},   // CABASA
    {11, 0, 12, 2584, 0},   // CABASA
    {11, 0, 24, 4096, 0},   // CABASA
};
static const TkGesture TK_SHAKE_GESTURES[4] = {{0, 4}, {4, 4}, {8, 3}, {11, 3}};

// ---------------------------------------------------------------- SCRAPE
static const TkZone TK_SCRAPE_ZONES[25] = {
    {2, 12645, 8388608, 1168, -8, 0},   // 0 GUIRO SHORT: guiro_short.wav
    {12649, 15434, 8388608, 1265, 0, 0},   // 1 GUIRO SHORT: guiro_short2.wav
    {28085, 15434, 8388608, 869, -49, 0},   // 2 GUIRO SHORT: guiro_short3.wav
    {43521, 15180, 8388608, 1339, 0, 0},   // 3 GUIRO SHORT: guiro_short4.wav
    {58703, 13422, 8388608, 1706, 0, 0},   // 4 GUIRO SHORT: guiro_short5.wav
    {72127, 22050, 8388608, 1570, -22, 0},   // 5 GUIRO TAP: Guiro_Hit_rr1_Mid.wav
    {94179, 22050, 8388608, 2161, 0, 0},   // 6 GUIRO TAP: Guiro_Hit_rr2_Mid.wav
    {116231, 22880, 8388608, 884, -6, 0},   // 7 GUIRO LONG: guiro_long.wav
    {139113, 35280, 8388608, 1061, 0, 0},   // 8 GUIRO LONG: guiro_long2.wav
    {174395, 27280, 8388608, 838, -13, 0},   // 9 GUIRO LONG: gurio_long4.wav
    {201677, 44100, 8388608, 2800, 0, 0},   // 10 GUIRO FAST: Guiro_Fast_rr1_Mid.wav
    {245779, 57330, 8388608, 1553, 0, 0},   // 11 GUIRO MED: Guiro_Med_rr1_Mid.wav
    {303111, 83790, 8388608, 1655, 0, 0},   // 12 GUIRO SLOW: Guiro_Slow_rr2_Mid.wav
    {386903, 39380, 8388608, 635, 0, 0},   // 13 GUIRO SWEEP: guiro_superlong.wav
    {426285, 60800, 6086972, 2588, 0, 0},   // 14 VIBRASLAP: vibraslap_rr1.wav
    {2, 60800, 6086972, 2415, -5, 1},   // 15 VIBRASLAP: vibraslap_rr3.wav
    {60804, 26460, 8388608, 1356, -11, 1},   // 16 RATCHET: Ratchet1_Crank_rr1_Mid.wav
    {87266, 26460, 8388608, 1468, 0, 1},   // 17 RATCHET: Ratchet1_Crank_rr3_Mid.wav
    {113728, 26460, 8388608, 1688, 0, 1},   // 18 RATCHET: Ratchet2_Crank_v1_rr1_Mid.wav
    {140190, 26460, 8388608, 1398, -7, 1},   // 19 RATCHET: Ratchet2_Crank_v1_rr2_Mid.wav
    {166652, 51200, 6086972, 1035, 0, 1},   // 20 RATCHET FAST: Ratchet1_Fast_rr1_Mid.wav
    {217854, 57600, 6086972, 977, 0, 1},   // 21 RATCHET SLOW: Ratchet2_Slow_rr1_Mid.wav
    {275456, 57600, 6086972, 2868, 0, 1},   // 22 METAL SCRAPE: bell_tree_metalscrape1.wav
    {333058, 51200, 6086972, 2907, 0, 1},   // 23 WOOD SCRAPE: bell_tree_woodscrape1.wav
    {384260, 51200, 6086972, 2221, 0, 1},   // 24 BELL SCRAPE: bell_tree_scrape1.wav
};
static const TkArt TK_SCRAPE_ARTS[22] = {
    {{0, 0, 0, 0}, {5, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F GUIRO SHORT
    {{5, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F# GUIRO TAP
    {{7, 0, 0, 0}, {3, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // G GUIRO LONG
    {{10, 0, 0, 0}, {1, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // G# GUIRO FAST
    {{11, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A GUIRO MED
    {{12, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A# GUIRO SLOW
    {{13, 0, 0, 0}, {1, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // B GUIRO SWEEP
    {{14, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // C VIBRASLAP
    {{14, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 55, 0, 0, 4096},   // C# VIBRASLAP DAMP
    {{16, 0, 0, 0}, {4, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // D RATCHET
    {{20, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // D# RATCHET FAST
    {{21, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // E RATCHET SLOW
    {{22, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 2303},   // F' METAL SCRAPE
    {{23, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 2303},   // F#' WOOD SCRAPE
    {{24, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 2303},   // G' BELL SCRAPE
    {{7, 0, 0, 0}, {3, 0, 0, 0}, 1, 6, 0, 0, 0, 4096},   // G#' GUIRO BACK
    {{14, 0, 0, 0}, {2, 0, 0, 0}, 1, 6, 0, 0, 0, 4096},   // A' VIBRASLAP BACK
    {{22, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // A#' METAL BACK
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' GUIRO LONG-SHRT
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' GUIRO CHA
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' RATCHET DOUBLE
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // D#' SCRAPE + SLAP
};
static const TkStep TK_SCRAPE_STEPS[10] = {
    {2, 0, 0, 4096, 0},   // GUIRO LONG
    {0, 0, 48, 2900, 0},   // GUIRO SHORT
    {0, 0, 72, 2303, 0},   // GUIRO SHORT
    {0, 0, 0, 3254, 0},   // GUIRO SHORT
    {0, 0, 24, 2303, 0},   // GUIRO SHORT
    {2, 0, 48, 4096, 0},   // GUIRO LONG
    {9, 0, 0, 4096, 0},   // RATCHET
    {9, 0, 24, 2584, 0},   // RATCHET
    {3, 0, 0, 2900, 0},   // GUIRO FAST
    {7, 0, 48, 4096, 0},   // VIBRASLAP
};
static const TkGesture TK_SCRAPE_GESTURES[4] = {{0, 3}, {3, 3}, {6, 2}, {8, 2}};

// ---------------------------------------------------------------- JINGLE
static const TkZone TK_JINGLE_ZONES[34] = {
    {2, 13230, 8388608, 1375, 0, 0},   // 0 TAMBOURINE: tamb3_rr1.wav
    {13234, 11528, 8388608, 1243, -10, 0},   // 1 TAMBOURINE: tamb3_rr2.wav
    {24764, 12889, 8388608, 1628, 0, 0},   // 2 TAMBOURINE: tamb3_rr3.wav
    {37655, 11440, 8388608, 1431, 0, 0},   // 3 TAMBOURINE: tamb3_rr4.wav
    {49097, 11000, 8388608, 1608, 0, 0},   // 4 TAMBOURINE: tamb3_rr5.wav
    {60099, 12449, 8388608, 1070, -31, 0},   // 5 TAMBOURINE: tamb3_rr6.wav
    {72550, 12200, 8388608, 1161, -20, 0},   // 6 TAMBOURINE: tamb3_rr7.wav
    {84752, 12593, 8388608, 1285, -6, 0},   // 7 TAMBOURINE: tamb3_rr8.wav
    {97347, 30869, 8388608, 289, -194, 0},   // 8 TAMB OPEN: Tamb1_Hit_v1_rr1_Mid.wav
    {128218, 30869, 8388608, 1167, 0, 0},   // 9 TAMB OPEN: Tamb1_Hit_v2_rr1_Mid.wav
    {159089, 26460, 8388608, 403, -203, 0},   // 10 TAMB 2: Tamb2_Hit_v1_rr1_Mid.wav
    {185551, 19469, 8388608, 1737, 0, 0},   // 11 TAMB 2: Tamb2_Hit_v2_rr2_Mid.wav
    {205022, 13230, 8388608, 1234, 0, 0},   // 12 TAMB BRIGHT: tamb2_rr1.wav
    {218254, 9837, 8388608, 1101, 0, 0},   // 13 TAMB BRIGHT: tamb2_rr2.wav
    {228093, 10695, 8388608, 919, -14, 0},   // 14 TAMB BRIGHT: tamb2_rr3.wav
    {238790, 9240, 8388608, 849, -25, 0},   // 15 TAMB BRIGHT: tamb2_rr4.wav
    {248032, 11216, 8388608, 496, 0, 0},   // 16 TAMB UP: tambourine_up_rr1.wav
    {259250, 12247, 8388608, 437, -9, 0},   // 17 TAMB UP: tambourine_up_rr2.wav
    {271499, 19845, 8388608, 1116, 0, 0},   // 18 TAMB DOWN: tambourine_down_rr1.wav
    {291346, 19845, 8388608, 1087, -2, 0},   // 19 TAMB DOWN: tambourine_down_rr2.wav
    {311193, 30456, 8388608, 728, 0, 0},   // 20 TAMB SHAKE: Tamb1_Shake_rr1_Mid.wav
    {341651, 30869, 8388608, 628, -10, 0},   // 21 TAMB SHAKE: Tamb1_Shake_rr2_Mid.wav
    {372522, 26460, 8388608, 1026, 0, 0},   // 22 TAMB SHAKE 2: Tamb2_Shake_rr3_Mid.wav
    {398984, 26460, 8388608, 789, -18, 0},   // 23 TAMB SHAKE 2: Tamb2_Shake_rr4_Mid.wav
    {425446, 41895, 8388608, 1090, -2, 0},   // 24 SLEIGH: Sleighbells_Hit_rr1_Mid.wav
    {467343, 41895, 8388608, 1120, 0, 0},   // 25 SLEIGH: Sleighbells_Hit_rr2_Mid.wav
    {2, 44100, 8388608, 963, -18, 1},   // 26 OLD SLEIGH: sleighbell2_hit_2.wav
    {44104, 44100, 8388608, 1096, 0, 1},   // 27 OLD SLEIGH: sleighbell2_hit_loud.wav
    {88206, 70400, 6086972, 909, 0, 1},   // 28 TAMB ROLL: Tamb1_Roll_v3_rr1_Mid.wav
    {158608, 70400, 6086972, 1124, 0, 1},   // 29 TAMB ROLL 2: Tamb2_Roll_v3_rr1_Mid.wav
    {229010, 70400, 6086972, 1140, 0, 1},   // 30 OLD ROLL FAST: tamb2_rollFast.wav
    {299412, 70400, 6086972, 1493, 0, 1},   // 31 OLD ROLL SLOW: tamb2_rollSlow.wav
    {369814, 70400, 6086972, 1340, 0, 1},   // 32 SLEIGH SHAKE: sleighbell1_shake1.wav
    {440216, 70400, 6086972, 1112, 0, 1},   // 33 SLEIGH SHAKE 2: sleighbell2_shake1.wav
};
static const TkArt TK_JINGLE_ARTS[24] = {
    {{0, 0, 0, 0}, {8, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F TAMBOURINE
    {{0, 0, 0, 0}, {8, 0, 0, 0}, 1, 0, 60, 0, 0, 4096},   // F# TAMB MUTE
    {{8, 9, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G TAMB OPEN
    {{10, 11, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G# TAMB 2
    {{12, 0, 0, 0}, {4, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A TAMB BRIGHT
    {{16, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A# TAMB UP
    {{18, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // B TAMB DOWN
    {{20, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // C TAMB SHAKE
    {{22, 0, 0, 0}, {2, 0, 0, 0}, 1, 4, 0, 0, 0, 4096},   // C# TAMB SHAKE 2
    {{24, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // D SLEIGH
    {{24, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 60, 0, 0, 4096},   // D# SLEIGH MUTE
    {{26, 27, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // E OLD SLEIGH
    {{28, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // F' TAMB ROLL
    {{29, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // F#' TAMB ROLL 2
    {{30, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // G' OLD ROLL FAST
    {{31, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // G#' OLD ROLL SLOW
    {{32, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A' SLEIGH SHAKE
    {{33, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // A#' SLEIGH SHAKE 2
    {{8, 9, 0, 0}, {1, 1, 0, 0}, 2, 2, 0, 0, 0, 4096},   // B' TAMB BACK
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' TAMB FLAM
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' SHAKE + HIT
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' TAMB 16THS
    {{24, 0, 0, 0}, {2, 0, 0, 0}, 1, 2, 0, 0, 0, 4096},   // D#' SLEIGH BACK
    {{28, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // E' ROLL BACK
};
static const TkStep TK_JINGLE_STEPS[8] = {
    {0, 0, 32768, 1295, 0},   // TAMBOURINE
    {0, 0, 32794, 4096, 0},   // TAMBOURINE
    {7, 0, 0, 2584, 0},   // TAMB SHAKE
    {0, 0, 24, 4096, 0},   // TAMBOURINE
    {0, 0, 0, 4096, 0},   // TAMBOURINE
    {1, 0, 24, 1631, 0},   // TAMB MUTE
    {0, 0, 48, 2900, 0},   // TAMBOURINE
    {1, 0, 72, 1453, 0},   // TAMB MUTE
};
static const TkGesture TK_JINGLE_GESTURES[3] = {{0, 2}, {2, 2}, {4, 4}};

// ---------------------------------------------------------------- SKIN
static const TkZone TK_SKIN_ZONES[76] = {
    {2, 13440, 6086972, 131, -292, 0},   // 0 CONGA: Conga_HitN_v1_rr1_Sum.wav
    {13444, 13440, 6086972, 690, -61, 0},   // 1 CONGA: Conga_HitN_v2_rr1_Sum.wav
    {26886, 13440, 6086972, 730, -53, 0},   // 2 CONGA: Conga_HitN_v2_rr2_Sum.wav
    {40328, 13440, 6086972, 1080, 0, 0},   // 3 CONGA: Conga_HitN_v3_rr1_Sum.wav
    {53770, 13440, 6086972, 1056, -2, 0},   // 4 CONGA: Conga_HitN_v3_rr2_Sum.wav
    {67212, 9600, 6086972, 255, -224, 0},   // 5 CONGA MUTE: Conga_HitFM_v1_rr1_Sum.wav
    {76814, 9600, 6086972, 1441, 0, 0},   // 6 CONGA MUTE: Conga_HitFM_v2_rr1_Sum.wav
    {86416, 9600, 6086972, 1137, -17, 0},   // 7 CONGA MUTE: Conga_HitFM_v2_rr2_Sum.wav
    {96018, 12160, 6086972, 104, -302, 0},   // 8 QUINTO: Quinto_HitN_v1_rr1_Sum.wav
    {108180, 12160, 6086972, 291, -160, 0},   // 9 QUINTO: Quinto_HitN_v2_rr1_Sum.wav
    {120342, 12160, 6086972, 321, -146, 0},   // 10 QUINTO: Quinto_HitN_v2_rr2_Sum.wav
    {132504, 12160, 6086972, 997, 0, 0},   // 11 QUINTO: Quinto_HitN_v3_rr1_Sum.wav
    {144666, 12160, 6086972, 843, -12, 0},   // 12 QUINTO: Quinto_HitN_v3_rr2_Sum.wav
    {156828, 9600, 6086972, 136, -270, 0},   // 13 QUINTO MUTE: Quinto_HitFM1_v1_rr1_Sum.wav
    {166430, 9600, 6086972, 882, -10, 0},   // 14 QUINTO MUTE: Quinto_HitFM1_v2_rr1_Sum.wav
    {176032, 9600, 6086972, 1025, 0, 0},   // 15 QUINTO MUTE: Quinto_HitFM1_v2_rr2_Sum.wav
    {185634, 14400, 6086972, 281, -174, 0},   // 16 TUMBA: Tumba_HitN_v2_rr1_Sum.wav
    {200036, 14400, 6086972, 538, -84, 0},   // 17 TUMBA: Tumba_HitN_v3_rr1_Sum.wav
    {214438, 14400, 6086972, 458, -107, 0},   // 18 TUMBA: Tumba_HitN_v3_rr2_Sum.wav
    {228840, 14400, 6086972, 811, -27, 0},   // 19 TUMBA: Tumba_HitN_v4_rr1_Sum.wav
    {243242, 14400, 6086972, 1201, 0, 0},   // 20 TUMBA: Tumba_HitN_v4_rr2_Sum.wav
    {257644, 9600, 6086972, 136, -337, 0},   // 21 TUMBA MUTE: Tumba_HitFM_v2_rr1_Sum.wav
    {267246, 9600, 6086972, 668, -116, 0},   // 22 TUMBA MUTE: Tumba_HitFM_v3_rr1_Sum.wav
    {276848, 9600, 6086972, 752, -100, 0},   // 23 TUMBA MUTE: Tumba_HitFM_v3_rr2_Sum.wav
    {286450, 9600, 6086972, 1455, -8, 0},   // 24 TUMBA MUTE: Tumba_HitFM_v4_rr1_Sum.wav
    {296052, 9600, 6086972, 1628, 0, 0},   // 25 TUMBA MUTE: Tumba_HitFM_v4_rr2_Sum.wav
    {305654, 11199, 6086972, 195, -302, 0},   // 26 BONGO HIGH: BongoH_Hit1_v1_rr1_Mid.wav
    {316855, 11199, 6086972, 540, -160, 0},   // 27 BONGO HIGH: BongoH_Hit1_v2_rr1_Mid.wav
    {328056, 11199, 6086972, 431, -192, 0},   // 28 BONGO HIGH: BongoH_Hit1_v2_rr2_Mid.wav
    {339257, 11199, 6086972, 2089, 0, 0},   // 29 BONGO HIGH: BongoH_Hit1_v3_rr1_Mid.wav
    {350458, 11199, 6086972, 1399, -28, 0},   // 30 BONGO HIGH: BongoH_Hit1_v3_rr2_Mid.wav
    {361659, 12160, 6086972, 139, -333, 0},   // 31 BONGO LOW: BongoL_Hit1_v1_rr1_Mid.wav
    {373821, 12160, 6086972, 404, -185, 0},   // 32 BONGO LOW: BongoL_Hit1_v2_rr1_Mid.wav
    {385983, 12160, 6086972, 514, -151, 0},   // 33 BONGO LOW: BongoL_Hit1_v2_rr2_Mid.wav
    {398145, 12160, 6086972, 1492, -3, 0},   // 34 BONGO LOW: BongoL_Hit1_v3_rr1_Mid.wav
    {410307, 12160, 6086972, 1559, 0, 0},   // 35 BONGO LOW: BongoL_Hit1_v3_rr2_Mid.wav
    {422469, 8000, 6086972, 699, -153, 0},   // 36 BONGO HIGH MUTE: BongoH_HitMuted1_v1_rr1_Mid.wav
    {430471, 8000, 6086972, 1478, -49, 0},   // 37 BONGO HIGH MUTE: BongoH_HitMuted1_v2_rr1_Mid.wav
    {438473, 8000, 6086972, 1542, -43, 0},   // 38 BONGO HIGH MUTE: BongoH_HitMuted1_v2_rr2_Mid.wav
    {446475, 8000, 6086972, 1844, -18, 0},   // 39 BONGO HIGH MUTE: BongoH_HitMuted1_v3_rr1_Mid.wav
    {454477, 8000, 6086972, 2403, 0, 0},   // 40 BONGO HIGH MUTE: BongoH_HitMuted1_v3_rr2_Mid.wav
    {462479, 16000, 6086972, 224, -210, 0},   // 41 DARBUKA DOUM: Darbuka_1_hit_vl1_rr1.wav
    {478481, 16000, 6086972, 234, -204, 0},   // 42 DARBUKA DOUM: Darbuka_1_hit_vl1_rr2.wav
    {494483, 16000, 6086972, 955, -8, 0},   // 43 DARBUKA DOUM: Darbuka_1_hit_vl2_rr1.wav
    {510485, 16000, 6086972, 1074, 0, 0},   // 44 DARBUKA DOUM: Darbuka_1_hit_vl2_rr2.wav
    {2, 8000, 6086972, 111, -370, 1},   // 45 BONGO LOW MUTE: BongoL_HitMuted2_v1_rr1_Mid.wav
    {8004, 8000, 6086972, 882, -83, 1},   // 46 BONGO LOW MUTE: BongoL_HitMuted2_v2_rr1_Mid.wav
    {16006, 8000, 6086972, 876, -83, 1},   // 47 BONGO LOW MUTE: BongoL_HitMuted2_v2_rr2_Mid.wav
    {24008, 8000, 6086972, 1675, 0, 1},   // 48 BONGO LOW MUTE: BongoL_HitMuted2_v3_rr1_Mid.wav
    {32010, 8000, 6086972, 1523, -7, 1},   // 49 BONGO LOW MUTE: BongoL_HitMuted2_v3_rr2_Mid.wav
    {40012, 11199, 6086972, 566, -162, 1},   // 50 DARBUKA TEK: Darbuka_2_hit_vl1_rr1.wav
    {51213, 11199, 6086972, 2109, 0, 1},   // 51 DARBUKA TEK: Darbuka_2_hit_vl2_rr1.wav
    {62414, 10536, 6086972, 1569, -21, 1},   // 52 DARBUKA TEK: Darbuka_2_hit_vl2_rr2.wav
    {72952, 9600, 6086972, 660, -148, 1},   // 53 DARBUKA KA: Darbuka_3_hit_vl1_rr1.wav
    {82554, 9600, 6086972, 1962, 0, 1},   // 54 DARBUKA KA: Darbuka_3_hit_vl2_rr1.wav
    {92156, 9600, 6086972, 1881, -3, 1},   // 55 DARBUKA KA: Darbuka_3_hit_vl2_rr2.wav
    {101758, 11199, 6086972, 1496, -60, 1},   // 56 DARBUKA SLAP: Darbuka_4_hit_vl1_rr1.wav
    {112959, 11199, 6086972, 2228, -4, 1},   // 57 DARBUKA SLAP: Darbuka_4_hit_vl2_rr1.wav
    {124160, 11199, 6086972, 2370, 0, 1},   // 58 DARBUKA SLAP: Darbuka_4_hit_vl2_rr2.wav
    {135361, 9600, 6086972, 1053, -87, 1},   // 59 DARBUKA RIM: Darbuka_5_hit_vl1_rr1.wav
    {144963, 9600, 6086972, 2074, 0, 1},   // 60 DARBUKA RIM: Darbuka_5_hit_vl2_rr1.wav
    {154565, 9600, 6086972, 1865, -7, 1},   // 61 DARBUKA RIM: Darbuka_5_hit_vl2_rr2.wav
    {164167, 11199, 6086972, 194, -317, 1},   // 62 FRAME MUTE: HDrumL_HitMuted_v2_rr1_Sum.wav
    {175368, 11199, 6086972, 2089, 0, 1},   // 63 FRAME MUTE: HDrumL_HitMuted_v3_rr1_Sum.wav
    {186569, 11199, 6086972, 1724, -13, 1},   // 64 FRAME MUTE: HDrumL_HitMuted_v3_rr2_Sum.wav
    {197770, 20800, 6086972, 121, -338, 1},   // 65 FRAME DRUM: HDrumL_Hit_v2_rr1_Sum.wav
    {218572, 20800, 6086972, 1136, -27, 1},   // 66 FRAME DRUM: HDrumL_Hit_v3_rr1_Sum.wav
    {239374, 20800, 6086972, 1663, 0, 1},   // 67 FRAME DRUM: HDrumL_Hit_v3_rr2_Sum.wav
    {260176, 9600, 6086972, 1871, 0, 1},   // 68 SM FRAME MUTE: HDrumS_HitMuted_v3_rr1_Sum.wav
    {269778, 9600, 6086972, 1670, -8, 1},   // 69 SM FRAME MUTE: HDrumS_HitMuted_v3_rr2_Sum.wav
    {279380, 17600, 6086972, 2002, 0, 1},   // 70 SMALL FRAME: HDrumS_Hit_v3_rr1_Sum.wav
    {296982, 17600, 6086972, 1420, -24, 1},   // 71 SMALL FRAME: HDrumS_Hit_v3_rr2_Sum.wav
    {314584, 44799, 6086972, 679, -100, 1},   // 72 BONGO ROLL: BongoH_Roll_v2_rr1_Mid.wav
    {359385, 44799, 6086972, 1392, 0, 1},   // 73 BONGO ROLL: BongoH_Roll_v3_rr1_Mid.wav
    {404186, 44799, 6086972, 302, -229, 1},   // 74 BONGO LOW ROLL: BongoL_Roll_v2_rr1_Mid.wav
    {448987, 44799, 6086972, 1576, 0, 1},   // 75 BONGO LOW ROLL: BongoL_Roll_v3_rr1_Mid.wav
};
static const TkArt TK_SKIN_ARTS[24] = {
    {{0, 1, 3, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // F CONGA
    {{5, 6, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F# CONGA MUTE
    {{8, 9, 11, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // G QUINTO
    {{13, 14, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G# QUINTO MUTE
    {{16, 17, 19, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // A TUMBA
    {{21, 22, 24, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // A# TUMBA MUTE
    {{26, 27, 29, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // B BONGO HIGH
    {{31, 32, 34, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // C BONGO LOW
    {{36, 37, 39, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // C# BONGO HIGH MUTE
    {{41, 43, 0, 0}, {2, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // D DARBUKA DOUM
    {{45, 46, 48, 0}, {1, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // D# BONGO LOW MUTE
    {{50, 51, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // E DARBUKA TEK
    {{53, 54, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F' DARBUKA KA
    {{56, 57, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F#' DARBUKA SLAP
    {{59, 60, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G' DARBUKA RIM
    {{62, 63, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G#' FRAME MUTE
    {{65, 66, 0, 0}, {1, 2, 0, 0}, 2, 0, 0, 0, 0, 4096},   // A' FRAME DRUM
    {{68, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // A#' SM FRAME MUTE
    {{70, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // B' SMALL FRAME
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' CONGA FLOURISH
    {{72, 73, 0, 0}, {1, 1, 0, 0}, 2, 5, 0, 0, 0, 4096},   // C#' BONGO ROLL
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // D' TUMBAO
    {{74, 75, 0, 0}, {1, 1, 0, 0}, 2, 5, 0, 0, 0, 4096},   // D#' BONGO LOW ROLL
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // E' MARTILLO
};
static const TkStep TK_SKIN_STEPS[11] = {
    {2, 0, 0, 2584, 0},   // QUINTO
    {2, 0, 16, 2053, 0},   // QUINTO
    {0, 0, 32, 3254, 0},   // CONGA
    {4, 0, 48, 4096, 0},   // TUMBA
    {1, 0, 0, 2053, 0},   // CONGA MUTE
    {0, 0, 36, 4096, 0},   // CONGA
    {0, 0, 48, 2900, 0},   // CONGA
    {6, 0, 0, 4096, 0},   // BONGO HIGH
    {8, 0, 24, 1631, 0},   // BONGO HIGH MUTE
    {8, 0, 48, 2053, 0},   // BONGO HIGH MUTE
    {7, 0, 72, 3254, 0},   // BONGO LOW
};
static const TkGesture TK_SKIN_GESTURES[3] = {{0, 4}, {4, 3}, {7, 4}};

// ---------------------------------------------------------------- JUNK
static const TkZone TK_JUNK_ZONES[42] = {
    {2, 19200, 6086972, 259, -239, 0},   // 0 BRAKE DRUM: BrakeDrum1_Hammer_v1_rr1_Mid.wav
    {19204, 19200, 6086972, 819, -80, 0},   // 1 BRAKE DRUM: BrakeDrum1_Hammer_v2_rr1_Mid.wav
    {38406, 19200, 6086972, 1451, 0, 0},   // 2 BRAKE DRUM: BrakeDrum1_Hammer_v3_rr1_Mid.wav
    {57608, 19200, 6086972, 90, -308, 0},   // 3 BRAKE SOFT: BrakeDrum1_YarnM_v2_rr1_Mid.wav
    {76810, 19200, 6086972, 822, 0, 0},   // 4 BRAKE SOFT: BrakeDrum1_YarnM_v3_rr1_Mid.wav
    {96012, 19200, 6086972, 633, -84, 0},   // 5 BRAKE 2: BrakeDrum2_Hammer1_v1_rr1_Mid.wav
    {115214, 19200, 6086972, 1161, 0, 0},   // 6 BRAKE 2: BrakeDrum2_Hammer1_v2_rr1_Mid.wav
    {134416, 38400, 6086972, 256, -247, 0},   // 7 BRAKE RING: BrakeDrum1_Susp_v1_rr1_Mid.wav
    {172818, 34035, 6086972, 1515, 0, 0},   // 8 BRAKE RING: BrakeDrum1_Susp_v3_rr1_Mid.wav
    {206855, 22399, 6086972, 142, -375, 0},   // 9 PIPE: BrakeDrum2_Hammer3_v1_rr1_Mid.wav
    {229256, 22399, 6086972, 566, -183, 0},   // 10 PIPE: BrakeDrum2_Hammer3_v2_rr1_Mid.wav
    {251657, 21747, 6086972, 2117, 0, 0},   // 11 PIPE: BrakeDrum2_Hammer3_v3_rr1_Mid.wav
    {273406, 28800, 6086972, 20, -467, 0},   // 12 ANVIL: Anvil_Hit1_v1_rr1_Mid.wav
    {302208, 28800, 6086972, 184, -158, 0},   // 13 ANVIL: Anvil_Hit1_v2_rr1_Mid.wav
    {331010, 28800, 6086972, 574, 0, 0},   // 14 ANVIL: Anvil_Hit1_v3_rr1_Mid.wav
    {359812, 25600, 6086972, 25, -480, 0},   // 15 ANVIL 2: Anvil_Hit2_v1_rr1_Mid.wav
    {385414, 25600, 6086972, 156, -225, 0},   // 16 ANVIL 2: Anvil_Hit2_v2_rr1_Mid.wav
    {411016, 25600, 6086972, 792, 0, 0},   // 17 ANVIL 2: Anvil_Hit2_v3_rr1_Mid.wav
    {436618, 16000, 6086972, 81, -360, 0},   // 18 ANVIL TAP: Anvil_Hit3_v1_rr1_Mid.wav
    {452620, 15916, 6086972, 203, -232, 0},   // 19 ANVIL TAP: Anvil_Hit3_v2_rr1_Mid.wav
    {468538, 16000, 6086972, 1080, 0, 0},   // 20 ANVIL TAP: Anvil_Hit3_v3_rr1_Mid.wav
    {484540, 11199, 6086972, 379, -203, 0},   // 21 CRATE SLAP: Cajon_hit3_p_rr1.wav
    {495741, 11199, 6086972, 360, -210, 0},   // 22 CRATE SLAP: Cajon_hit3_p_rr2.wav
    {506942, 11199, 6086972, 1152, -49, 0},   // 23 CRATE SLAP: Cajon_hit3_mp_rr1.wav
    {2, 11199, 6086972, 1023, -65, 1},   // 24 CRATE SLAP: Cajon_hit3_mp_rr2.wav
    {11203, 11199, 6086972, 1765, 0, 1},   // 25 CRATE SLAP: Cajon_hit3_f_rr1.wav
    {22404, 11199, 6086972, 1511, -11, 1},   // 26 CRATE SLAP: Cajon_hit3_f_rr2.wav
    {33605, 14400, 6086972, 284, -251, 1},   // 27 CRATE: Cajon_hit1_mp_rr1.wav
    {48007, 14400, 6086972, 312, -238, 1},   // 28 CRATE: Cajon_hit1_mp_rr2.wav
    {62409, 14400, 6086972, 775, -112, 1},   // 29 CRATE: Cajon_hit1_f_rr1.wav
    {76811, 14400, 6086972, 830, -103, 1},   // 30 CRATE: Cajon_hit1_f_rr2.wav
    {91213, 14400, 6086972, 1726, -1, 1},   // 31 CRATE: Cajon_hit1_fff_rr1.wav
    {105615, 14400, 6086972, 1748, 0, 1},   // 32 CRATE: Cajon_hit1_fff_rr2.wav
    {120017, 12800, 6086972, 182, -303, 1},   // 33 CRATE KNOCK: Cajon_hit2_pp_rr1.wav
    {132819, 12800, 6086972, 193, -295, 1},   // 34 CRATE KNOCK: Cajon_hit2_pp_rr2.wav
    {145621, 12800, 6086972, 796, -98, 1},   // 35 CRATE KNOCK: Cajon_hit2_mp_rr1.wav
    {158423, 12800, 6086972, 795, -98, 1},   // 36 CRATE KNOCK: Cajon_hit2_mp_rr2.wav
    {171225, 12800, 6086972, 1686, 0, 1},   // 37 CRATE KNOCK: Cajon_hit2_f_rr1.wav
    {184027, 12800, 6086972, 1534, -7, 1},   // 38 CRATE KNOCK: Cajon_hit2_f_rr2.wav
    {196829, 25600, 6086972, 1223, -80, 1},   // 39 SPRING: flexatone_slap1.wav
    {222431, 25600, 6086972, 3867, 0, 1},   // 40 SPRING: flexatone_slap2.wav
    {248033, 64000, 6086972, 617, 0, 1},   // 41 BOWED BRAKE: BrakeDrum1_Bowed_rr2_Mid.wav
};
static const TkArt TK_JUNK_ARTS[23] = {
    {{0, 1, 2, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // F BRAKE DRUM
    {{3, 4, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // F# BRAKE SOFT
    {{5, 6, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // G BRAKE 2
    {{5, 6, 0, 0}, {1, 1, 0, 0}, 2, 0, 60, 0, 0, 4096},   // G# BRAKE 2 DAMP
    {{7, 8, 0, 0}, {1, 1, 0, 0}, 2, 0, 0, 0, 0, 4096},   // A BRAKE RING
    {{9, 10, 11, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // A# PIPE
    {{12, 13, 14, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // B ANVIL
    {{15, 16, 17, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // C ANVIL 2
    {{15, 16, 17, 0}, {1, 1, 1, 0}, 3, 0, 65, 0, 0, 4096},   // C# ANVIL DAMP
    {{18, 19, 20, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 0, 4096},   // D ANVIL TAP
    {{21, 23, 25, 0}, {2, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // D# CRATE SLAP
    {{27, 29, 31, 0}, {2, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // E CRATE
    {{33, 35, 37, 0}, {2, 2, 2, 0}, 3, 0, 0, 0, 0, 4096},   // F' CRATE KNOCK
    {{39, 0, 0, 0}, {2, 0, 0, 0}, 1, 0, 0, 0, 0, 4096},   // F#' SPRING
    {{41, 0, 0, 0}, {1, 0, 0, 0}, 1, 5, 0, 0, 0, 4096},   // G' BOWED BRAKE
    {{0, 1, 2, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, -500, 4096},   // G#' BRAKE DOWN
    {{18, 19, 20, 0}, {1, 1, 1, 0}, 3, 0, 0, 0, 500, 4096},   // A' ANVIL UP
    {{41, 0, 0, 0}, {1, 0, 0, 0}, 1, 7, 0, 0, 0, 4096},   // A#' BOWED BACK
    {{12, 13, 14, 0}, {1, 1, 1, 0}, 3, 2, 0, 0, 0, 4096},   // B' ANVIL BACK
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 1, 0, 4096},   // C' CRATE DOUBLE
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 2, 0, 4096},   // C#' ANVIL DOUBLE
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 3, 0, 4096},   // D' BRAKE FLAM
    {{0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 4, 0, 4096},   // D#' JUNK PAIR
};
static const TkStep TK_JUNK_STEPS[9] = {
    {11, 0, 0, 4096, 0},   // CRATE
    {10, 0, 24, 3254, 0},   // CRATE SLAP
    {9, 0, 0, 4096, 0},   // ANVIL TAP
    {9, 0, 12, 2053, 0},   // ANVIL TAP
    {0, 0, 32768, 1295, 0},   // BRAKE DRUM
    {0, 0, 32790, 4096, 0},   // BRAKE DRUM
    {5, 0, 0, 3254, 0},   // PIPE
    {9, 0, 24, 2584, 0},   // ANVIL TAP
    {12, 0, 36, 2900, 0},   // CRATE KNOCK
};
static const TkGesture TK_JUNK_GESTURES[4] = {{0, 2}, {2, 2}, {4, 2}, {6, 3}};

static const TkCategory TK_CATEGORY[TK_CATEGORIES] = {
    {TK_CHIME_ZONES, 12, TK_CHIME_ARTS, 24, TK_CHIME_STEPS, TK_CHIME_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23}, 1709728, 1, 2, {473618, 364780}},
    {TK_BLOCK_ZONES, 32, TK_BLOCK_ARTS, 24, TK_BLOCK_STEPS, TK_BLOCK_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23}, 1154272, 3, 2, {521392, 39291}},
    {TK_BELL_ZONES, 29, TK_BELL_ARTS, 23, TK_BELL_STEPS, TK_BELL_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, -1}, 1684768, 5, 2, {512204, 313728}},
    {TK_SHAKE_ZONES, 30, TK_SHAKE_ARTS, 21, TK_SHAKE_STEPS, TK_SHAKE_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, -1, 15, 16, -1, 17, 18, 19, 20, -1}, 1264416, 7, 2, {509894, 105844}},
    {TK_SCRAPE_ZONES, 25, TK_SCRAPE_ARTS, 22, TK_SCRAPE_STEPS, TK_SCRAPE_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, -1, 18, 19, 20, 21, -1}, 1878016, 9, 2, {487087, 435462}},
    {TK_JINGLE_ZONES, 34, TK_JINGLE_ARTS, 24, TK_JINGLE_STEPS, TK_JINGLE_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23}, 2072640, 11, 2, {509240, 510618}},
    {TK_SKIN_ZONES, 76, TK_SKIN_ARTS, 24, TK_SKIN_STEPS, TK_SKIN_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23}, 2073472, 13, 2, {526487, 493788}},
    {TK_JUNK_ZONES, 42, TK_JUNK_ARTS, 23, TK_JUNK_STEPS, TK_JUNK_GESTURES, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, -1}, 1693280, 15, 2, {518143, 312035}},
};

static const char* const TK_CATEGORY_NAME[TK_CATEGORIES] = {"CHIME", "BLOCK", "BELL", "SHAKE", "SCRAPE", "JINGLE", "SKIN", "JUNK"};
static const char* const TK_CHIME_NAMES[24] = {"CHIME C", "CHIME C SHORT", "CHIME D", "CHIME D SHORT", "CHIME E", "CHIME E SHORT", "CHIME F#", "CHIME G#", "CHIME G# SHORT", "CHIME A#", "BELL TREE DOWN", "BELL TREE", "SWEEP DOWN", "SWEEP DOWN REV", "SWEEP UP", "SWEEP UP REV", "SWEEP FAST", "SWEEP FAST REV", "SHIMMER", "CASCADE DOWN", "CASCADE UP", "TWINKLE", "BELL TREE REV", "SWEEP + CHIME"};
static const char* const TK_BLOCK_NAMES[24] = {"WOOD HIGH", "WOOD HIGH MUTE", "WOOD LOW", "WOOD LOW MUTE", "CLAVES", "CLAVES 2", "STICKS", "LOG HIGH", "LOG HIGH MUTE", "LOG LOW", "LOG LOW MUTE", "WOOD HOLLOW", "SLAPSTICK", "TEMPLE 1", "TEMPLE 2", "TEMPLE 3", "TEMPLE 4", "TEMPLE 5", "WOOD PICCOLO", "WOOD DOUBLE", "CLAVES FLAM", "LOG PAIR", "WOOD TRIPLET", "TEMPLE RUN"};
static const char* const TK_BELL_NAMES[23] = {"COWBELL", "COWBELL MUTE", "COWBELL OPEN", "COW OPEN DAMP", "COW LOW", "COW LOW MUTE", "COW LOW DOUBLE", "AGOGO HIGH", "AGOGO HIGH DAMP", "AGOGO LOW", "AGOGO LOW DAMP", "OLD AGOGO", "HAND BELL", "HAND BELL 2", "HAND BELL 3", "OLD AGOGO 2", "COWBELL DOWN", "HAND BELL DAMP", "COWBELL UP", "AGOGO PAIR", "COWBELL FLAM", "AGOGO FIGURE", "COWBELL CHOKE"};
static const char* const TK_SHAKE_NAMES[21] = {"SHAKER", "SHAKER UP", "SHAKER DOWN", "SMALL UP", "SMALL DOWN", "TIGHT HIGH UP", "TIGHT HIGH DOWN", "TIGHT LOW UP", "TIGHT LOW DOWN", "SHAKER SLAP", "OLD SHAKE", "CABASA", "CABASA TWIST", "SHAKER BACK", "CABASA BACK", "SHAKER ROLL", "SHAKER ROLL 2", "SHAKE 16THS", "SHAKE BURST", "SHAKE PICKUP", "CABASA BURST"};
static const char* const TK_SCRAPE_NAMES[22] = {"GUIRO SHORT", "GUIRO TAP", "GUIRO LONG", "GUIRO FAST", "GUIRO MED", "GUIRO SLOW", "GUIRO SWEEP", "VIBRASLAP", "VIBRASLAP DAMP", "RATCHET", "RATCHET FAST", "RATCHET SLOW", "METAL SCRAPE", "WOOD SCRAPE", "BELL SCRAPE", "GUIRO BACK", "VIBRASLAP BACK", "METAL BACK", "GUIRO LONG-SHRT", "GUIRO CHA", "RATCHET DOUBLE", "SCRAPE + SLAP"};
static const char* const TK_JINGLE_NAMES[24] = {"TAMBOURINE", "TAMB MUTE", "TAMB OPEN", "TAMB 2", "TAMB BRIGHT", "TAMB UP", "TAMB DOWN", "TAMB SHAKE", "TAMB SHAKE 2", "SLEIGH", "SLEIGH MUTE", "OLD SLEIGH", "TAMB ROLL", "TAMB ROLL 2", "OLD ROLL FAST", "OLD ROLL SLOW", "SLEIGH SHAKE", "SLEIGH SHAKE 2", "TAMB BACK", "TAMB FLAM", "SHAKE + HIT", "TAMB 16THS", "SLEIGH BACK", "ROLL BACK"};
static const char* const TK_SKIN_NAMES[24] = {"CONGA", "CONGA MUTE", "QUINTO", "QUINTO MUTE", "TUMBA", "TUMBA MUTE", "BONGO HIGH", "BONGO LOW", "BONGO HIGH MUTE", "DARBUKA DOUM", "BONGO LOW MUTE", "DARBUKA TEK", "DARBUKA KA", "DARBUKA SLAP", "DARBUKA RIM", "FRAME MUTE", "FRAME DRUM", "SM FRAME MUTE", "SMALL FRAME", "CONGA FLOURISH", "BONGO ROLL", "TUMBAO", "BONGO LOW ROLL", "MARTILLO"};
static const char* const TK_JUNK_NAMES[23] = {"BRAKE DRUM", "BRAKE SOFT", "BRAKE 2", "BRAKE 2 DAMP", "BRAKE RING", "PIPE", "ANVIL", "ANVIL 2", "ANVIL DAMP", "ANVIL TAP", "CRATE SLAP", "CRATE", "CRATE KNOCK", "SPRING", "BOWED BRAKE", "BRAKE DOWN", "ANVIL UP", "BOWED BACK", "ANVIL BACK", "CRATE DOUBLE", "ANVIL DOUBLE", "BRAKE FLAM", "JUNK PAIR"};
static const char* const* const TK_ART_NAMES[TK_CATEGORIES] = {TK_CHIME_NAMES, TK_BLOCK_NAMES, TK_BELL_NAMES, TK_SHAKE_NAMES, TK_SCRAPE_NAMES, TK_JINGLE_NAMES, TK_SKIN_NAMES, TK_JUNK_NAMES};

#endif
