// TRINKET: the voice. Everything render does and nothing of the base, so the computer's renderer and tests compile it
// as the unit does. Freestanding: no library, no division, no floats, no allocation. REEL's and RELIC's voice is the
// model: linear interpolation at 88,200 frames a second, one gain ramp a block.
//
// TRINKET is a drum engine that sounds (docs/drum-engine.md): the drum's 24 keys each play one articulation of the
// category in memory (trinket_map.h). A note is up to TK_HEADS heads, each one recording played once, forwards or
// backwards, with its own envelope (a gesture's steps are heads that start later). The block:
//
//   heads (each: its zone, pitch, velocity layer and take; DAMP's hold and fall; ATTACK's fade in or boost; a held
//   articulation's release)  ->  DAMP's low pass  ->  AGE (tanh with a bias, the mid colour, two low pass poles, a
//   high pass; and a slow wobble of the pitch)  ->  pan  +  SPACE (a small room, its own per voice)  ->  out (stereo)
//
// LOCKED: a key and the settings always give the same sound: the layer from the velocity, a layer's first take (a
// gesture's later steps move on from it), nothing drawn at random and the wobble starting with the note.
// HUMAN: a take drawn at random (never the last one again), the layer's edge blurred, and a fixed small amount of
// pitch, level and timing drawn per hit (TK_HUMAN_AMOUNT). STRETCH is varispeed (pack 5), as a tape or record slowed
// or sped up: a recorded roll is read at 1 / STRETCH of its speed, so its pitch moves with its length (200 %: an
// octave down, twice as long), and a gesture's steps are spaced by STRETCH and each strike read at 1 / STRETCH. A
// single strike is not changed. What the note plays (category, mode, reverse, stretch) comes from the set values
// (TkSet), never from modulated ones; the continuous values (heard) may move.

#ifndef TRINKET_CORE_H
#define TRINKET_CORE_H

#include "trinket_map.h"
#include "trinket_tables.h"

// A computer's test may watch a head's life (tests define TK_TRACE before including this header); on the unit it is
// nothing. kind: TK_T_* below; v the voice, h the head's index (-1 none).
#ifndef TK_TRACE
#define TK_TRACE(kind, v, h)
#endif
enum { TK_T_START = 1, TK_T_END = 2, TK_T_QUIET = 3, TK_T_CROWD = 4, TK_T_STRUCK = 5, TK_T_RELEASE = 6, TK_T_CUT = 7,
       TK_T_NO_HEAD = 8, TK_T_STOLEN = 9, TK_T_GONE = 10 };

typedef unsigned int tk_u32;
typedef unsigned char tk_u8;

enum {
    TK_FRAMES = 128,
    TK_HEADS = 12,                                           // a voice's heads: sounding, falling, waiting (a gesture's steps)
    TK_BEGINS = 1, TK_ENDS = 2, TK_FRESH = 4, TK_CUT = 8,     // the base's OP1F_VOICE_ values
    TK_LOCKED = 0, TK_HUMAN = 1,
    TK_96TH_AT_90 = 612,                                     // frames (88,200 a second) of a 96th of a beat at 90 BPM
    TK_CHOKE_MUL = 24440,                                    // the voice struck again: -60 dB in 10 ms
    TK_CUT_MUL = 2072,                                       // cut by the play mode: -60 dB in 3 ms
    TK_QUIET_BLOCKS = 70,                                    // the room silent this long: the voice ends
    TK_SOUNDING_MOST = 6,                                    // heads sounding at once: every gesture's strikes ring whole;
                                                             // a seventh retires the oldest
    TK_RETIRE_MUL = 51008,                                   // a head retired so: -60 dB in 40 ms (Q16 a block)
    TK_PAN_CENTRE = 16,
    TK_HUMAN_AMOUNT = 45                                     // HUMAN's fixed amount (pack 4; VARIATION's old 0 to 100)
};

// The continuous values, as heard this block (0 to 100). PITCH 50 is the recording's pitch (+-12 semitones);
// ATTACK and DYNAMICS 50 are the recording as played.
enum { TK_PITCH = 0, TK_DAMP = 1, TK_AGE = 2, TK_ATTACK = 3, TK_DYNAMICS = 4, TK_SPACE = 5, TK_HEARD = 6 };

// The sound's values as the recipe declares them (more values, base 65), in this order: the knobs' (SOURCE, PITCH,
// DAMP, AGE), VARIATION (packs 1 to 3; kept so that a sound's numbering holds, read by nothing since pack 4), the
// knobs' with shift (ATTACK, DYNAMICS, SPACE; STRETCH last, which the dark blue knob turns with shift), the clicks'
// (MODE, REVERSE), then STRETCH (pack 4: a sound saved before has none, and the base gives it its start, 100 %).
enum { TK_V_SOURCE = 0, TK_V_PITCH = 1, TK_V_DAMP = 2, TK_V_AGE = 3, TK_V_VARIATION = 4, TK_V_ATTACK = 5,
       TK_V_DYNAMICS = 6, TK_V_SPACE = 7, TK_V_MODE = 8, TK_V_REVERSE = 9, TK_V_STRETCH = 10, TK_VALUES = 11 };
static const int TK_VALUE_REST[TK_VALUES] = {0, 50, 0, 0, 0, 50, 50, 0, 0, 0, 100};
static const int TK_VALUE_LOW[TK_VALUES] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50};
static const int TK_VALUE_HIGH[TK_VALUES] = {7, 100, 100, 100, 100, 100, 100, 100, 1, 1, 200};

// The set values: what the note plays, from the owner's own settings (never modulated).
struct TkSet { int category, mode, reverse, stretch; };    // stretch: 50 to 200 (%)

struct TkHead {
    const short* d;                 // the zone's first frame; 0: free
    tk_u32 frames;                  // the zone's frames
    tk_u32 pos, frac;               // frames played (forwards from the start, or backwards from the end), fraction Q16
    tk_u32 base_q16;                // the increment without PITCH or the wobble (Q16): the zone's rate, its
                                    // articulation's cents, the key's step, a HUMAN hit's cents
    tk_u32 amp;                     // its level (Q16): the zone, velocity, DYNAMICS, the articulation, the step
    int gain;                       // the gain the last block ended on (Q14)
    int env;                        // DAMP's envelope and the release (Q15)
    tk_u32 rise, risen;             // the fade in: its rise a block and how far it has come (Q16; risen 65,536: done)
    tk_u32 boost;                   // ATTACK above 50 (Q12 added at the start)
    tk_u32 age;                     // blocks played
    tk_u32 delay;                   // frames before it starts (a gesture's step, a HUMAN hit's timing)
    int damp_bias;                  // its articulation's own damping (0 to 100)
    int reverse, held, releasing;
    tk_u32 mul;                     // a forced fall (Q16 a block: choke, cut, release); 0 none
    tk_u32 gen;                     // the bank's generation when it began
};

struct TkVoice {
    TkHead head[TK_HEADS];
    int category;                   // the category the note plays
    int note_damp;                  // the note's articulation's damping (the voice's low pass follows it)
    int sounding;
    tk_u32 loudest;                 // its loudest head's gain this block (Q14), for the page
    tk_u32 clock;                   // the wobble's clock (blocks): from the note (LOCKED) or shared (HUMAN)
    int mode;
    int pan;                        // 0 to 32 (16 the centre)
    int dl;                         // DAMP's pole
    int s1, s2, a1, a2, hp;         // AGE: the mid colour's two poles, the two low pass poles, the high pass
    int comp, held;                 // AGE: the compressor's gain (Q15), the sample and hold's value
    tk_u32 phase;                   // AGE: the sample and hold's phase (Q16)
    tk_u32 quiet;                   // blocks the voice has had no head and the room nothing
    int room_live;                  // the line holds sound from the last blocks
    tk_u32 room_fill;               // steps written to the line since it was last empty (held at its length)
    tk_u32 room_at;                 // the line's write position
    int wall;                       // the room's wall pole
    short line[TK_ROOM_LINE];       // the room's line (93 ms at 44,100)
};

// The engine's own, shared by the voices (they render one after another, never at once). The frame thread (the
// loader, trinket_load.h, and the page) writes the bank words and the set values, single words; the audio writes the
// note words, which the frame thread reads.
enum { TK_PLACES = 8 };                                  // the drum's eight sounds
struct TkShare {
    // the bank: written by the loader
    const short* volatile bank[TK_BANKS_MOST];          // the category's banks once all are whole, else 0
    volatile int category;                              // the category whose banks those are, -1 none
    volatile tk_u32 gen;                                // counts on each time the bank is about to change
    // the set values of each drum sound riding TRINKET, from the frame thread (what a note plays never follows a
    // modulated value): valid once `known` has the sound's bit
    TkSet set[TK_PLACES];
    volatile tk_u32 known;
    // the notes: written by the audio
    volatile tk_u32 want, wanted;                       // the category the last note asked for (+1), notes begun
    volatile tk_u32 last_key, last_place, last_velocity;
    volatile tk_u32 level[8];                           // per voice: its loudest head's gain (Q14), 0 when silent
    volatile tk_u32 voice_key[8], voice_place[8];       // per voice: the key and drum sound it plays
    tk_u32 clock;                                       // the shared clock (blocks): the newest of the voices'
    tk_u32 rng;                                         // HUMAN's draws
    unsigned char last[TK_CATEGORIES][TK_KEYS];         // HUMAN: each articulation's last take (+1; 0 none)
    int fx[TK_FRAMES];                                  // the voice's block (16-bit values)
    int room_l[TK_FRAMES / 2], room_r[TK_FRAMES / 2];   // the room's taps summed, a step each (scratch)
};

// ---------------------------------------------------------------- small parts

static inline int tk_knob(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }
static inline int tk_clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

// a x b >> 16 for unsigned a, b (no 64-bit library call on the unit)
static inline tk_u32 tk_mulq16(tk_u32 a, tk_u32 b) {
    tk_u32 al = a & 0xFFFFu, ah = a >> 16, bl = b & 0xFFFFu, bh = b >> 16;
    return ((al * bl) >> 16) + al * bh + ah * bl + ((ah * bh) << 16);
}

static inline int tk_at(const int* knots, int v) {      // 21 knots, v 0 to 100, linear between
    v = tk_knob(v);
    int i = (v * 13108) >> 16, r = v - 5 * i;            // v / 5, exact for 0 to 100
    if (i == 20) return knots[20];
    int diff = knots[i + 1] - knots[i], frac = r * 13107;              // r / 5 in Q16
    if (diff > -32768 && diff < 32768) return knots[i] + ((diff * frac) >> 16);
    return knots[i] + (((diff >> 8) * frac) >> 8);
}

// 2^(x / 65536) in Q16 for x (octaves, Q16) from -16 to 14 octaves
static inline tk_u32 tk_exp2(int x) {
    int whole = x >> 16;                                  // floor
    tk_u32 f = (tk_u32)x & 0xFFFFu, i = f >> 8, r = f & 255u;
    tk_u32 m = (tk_u32)TK_EXP2[i] + ((((tk_u32)TK_EXP2[i + 1] - (tk_u32)TK_EXP2[i]) * r) >> 8);
    return whole >= 0 ? m << whole : m >> (-whole);
}
// the ratio of `cents` (Q16)
static inline tk_u32 tk_cents(int cents) { return tk_exp2((cents * 55924) >> 10); }        // cents / 1200 in Q16
// (pack 4: 55,924 / 1,024 = 65,536 / 1,200; packs 1 to 3 had 54,613, which made every interval 2.3 % small)
// the gain of `db16` (dB x 16) in Q16
static inline tk_u32 tk_db(int db16) { return tk_exp2(db16 * 680); }                      // dB / 6.0206 in Q16

static inline tk_u32 tk_random(TkShare* sh) {           // 16 bits
    sh->rng = sh->rng * 1664525u + 1013904223u;
    return sh->rng >> 16;
}
// a draw from -n to n
static inline int tk_spread(TkShare* sh, int n) { return (int)((tk_random(sh) * (tk_u32)(2 * n + 1)) >> 16) - n; }

// ---------------------------------------------------------------- the heads

static inline TkHead* tk_free_head(TkVoice* v) {
    TkHead* best = 0;
    for (int i = 0; i < TK_HEADS; ++i) {
        TkHead* h = &v->head[i];
        if (!h->d) return h;
        if (h->mul && (!best || h->gain < best->gain)) best = h;          // else the quietest one already falling
    }
    return best;
}

// STRETCH's place in TK_STRETCH_RATIO and TK_STRETCH_INV (50 % to 200 % in fives).
static inline int tk_stretch_index(int stretch) {
    stretch = stretch < 50 ? 50 : stretch > 200 ? 200 : stretch;
    return ((stretch - 50) * 13108) >> 16;                // / 5
}

// One articulation's hit as a head: its layer from the velocity, its take; `at` frames from now; read at `speed`
// (Q16: 100 / STRETCH for a gesture's strike or a recorded performance, else 1).
static void tk_hit(TkVoice* v, TkShare* sh, const TkSet* set, const int* heard, const TkCategory* cat, int art_i,
                   int step_i, int velocity, tk_u32 step, tk_u32 at, tk_u32 step_gain_q12, int step_cents, tk_u32 speed) {
    const TkArt* a = &cat->arts[art_i];
    if (!a->layers) return;
    int human = set->mode == TK_HUMAN, var = human ? TK_HUMAN_AMOUNT : 0;
    // the layer
    int vel = velocity;
    if (human && a->layers > 1) vel += tk_spread(sh, 4 + (var >> 3));
    vel = vel < 0 ? 0 : vel > 127 ? 127 : vel;
    int layer = (vel * (int)a->layers) >> 7;
    // the take
    int count = a->count[layer], take = 0;
    if (count > 1) {
        if (human) {
            unsigned char* last = &sh->last[set->category][art_i];
            take = (int)((tk_random(sh) * (tk_u32)count) >> 16);
            if (take + 1 == (int)*last) take = take + 1 < count ? take + 1 : 0;
            *last = (unsigned char)(take + 1);
        } else {
            take = step_i;                                // the first take; a gesture's later steps move on
            while (take >= count) take -= count;
        }
    }
    const TkZone* z = &cat->zones[a->first[layer] + take];
    const short* bank = sh->bank[z->bank];
    if (!bank) return;
    // the level: the zone (its natural level), DYNAMICS on the layer's place and the velocity, the articulation, the
    // step; HUMAN's spread
    int dyn = tk_knob(heard[TK_DYNAMICS]);
    int d2 = (dyn * 5243) >> 6;                           // DYNAMICS / 50, Q12 (4096 at 50)
    int range16 = a->layers > 1 ? 160 : 352;              // the velocity's range: 10 dB with layers, 22 without
    int shape = TK_VELOCITY[velocity >> 2];               // Q12
    int db16 = (((d2 - 4096) * (int)z->rel_db16) >> 12) - ((((range16 * shape) >> 12) * d2) >> 12);
    if (human) db16 += tk_spread(sh, (var * 28) >> 7);    // up to +-21 (1.3 dB) at 100
    tk_u32 amp = tk_mulq16((tk_u32)z->level_q12 << 4, tk_db(db16));
    amp = tk_mulq16(amp, (tk_u32)a->gain_q12 << 4);
    amp = tk_mulq16(amp, step_gain_q12 << 4);
    if (amp > (1u << 19)) amp = 1u << 19;
    // the pitch without PITCH: the zone's rate x the articulation's and step's cents x the key's step x HUMAN's spread
    int cents = a->cents + step_cents;
    if (human) cents += tk_spread(sh, (var * 26) >> 7);   // up to +-20 cents at 100
    tk_u32 base = tk_mulq16(z->inc_q24 >> 8, tk_cents(cents));   // Q16
    base = tk_mulq16(base, step >> 11);                   // step / 2^27 in Q16
    if ((a->flags & TK_STRETCHY) && speed == 65536u) speed = (tk_u32)TK_STRETCH_INV[tk_stretch_index(set->stretch)];
    if (speed != 65536u) base = tk_mulq16(base, speed);   // STRETCH's varispeed: pitch and length together
    int reverse = ((a->flags & TK_REVERSE) ? 1 : 0) ^ (set->reverse ? 1 : 0);
    tk_u32 start = 0;
    if (reverse) {                  // DAMP shortens a reversed note by starting it nearer its attack
        int dv = tk_knob(heard[TK_DAMP] + a->damp);
        tk_u32 life = (tk_u32)TK_DAMP_LIFE[21 * v->category + ((dv * 13108) >> 16)];
        if (dv > 0 && life < 65535u) {
            tk_u32 heard_frames = tk_mulq16(life << 7, base);           // life x 128 frames x the increment
            if (heard_frames < z->frames) start = z->frames - heard_frames;
        }
    }
    int atk = tk_knob(heard[TK_ATTACK]), age = tk_knob(heard[TK_AGE]);
    tk_u32 r1 = (tk_u32)tk_at(TK_ATTACK_RISE, atk), r2 = (tk_u32)tk_at(TK_AGE_RISE, age);
    tk_u32 rise = r1 < r2 ? r1 : r2, boost = (tk_u32)tk_at(TK_ATTACK_BOOST, atk);
    TkHead* h = tk_free_head(v);
    if (!h) { TK_TRACE(TK_T_NO_HEAD, v, -1); return; }
    if (h->d) TK_TRACE(TK_T_STOLEN, v, (int)(h - v->head));
    h->d = bank + z->offset;
    h->frames = z->frames;
    h->base_q16 = base;
    h->amp = amp;
    h->gain = 0;
    h->env = 32767;
    h->age = 0;
    h->delay = at;
    h->damp_bias = a->damp;
    h->reverse = reverse;
    h->held = (a->flags & TK_HELD) ? 1 : 0;
    h->releasing = 0;
    h->mul = 0;
    h->gen = sh->gen;
    h->frac = 0;
    h->pos = start;
    h->rise = rise;
    h->risen = h->rise >= 65536u ? 65536u : 0u;
    h->boost = boost;
}

// The gain a head ends this block on (Q14), after moving its envelope on by one block.
static inline int tk_head_gain(TkHead* h, int category, int damp_knob) {
    int dv = tk_knob(damp_knob + h->damp_bias);
    if (dv > 0) {
        int i = 21 * category;
        tk_u32 hold = (tk_u32)tk_at(TK_DAMP_HOLD + i, dv);
        if (h->age >= hold) h->env = (int)(((tk_u32)h->env * (tk_u32)tk_at(TK_DAMP_MUL + i, dv)) >> 16);
    }
    if (h->mul) h->env = (int)(((tk_u32)h->env * h->mul) >> 16);
    if (h->risen < 65536u) { h->risen += h->rise; if (h->risen > 65536u) h->risen = 65536u; }
    int t = (int)(h->amp >> 2);                                           // Q14
    t = (t * (h->env >> 3)) >> 12;
    if (h->boost && h->age < (tk_u32)TK_BOOST_BLOCKS)
        t = (t * (int)(4096u + ((h->boost * ((tk_u32)TK_BOOST_BLOCKS - h->age)) >> 3))) >> 12;
    if (h->risen < 65536u) t = (t * (int)(h->risen >> 4)) >> 12;
    return t > 65000 ? 65000 : t;
}

// n frames of a head added into w from p: linear interpolation, the gain in Q21 stepping dg a frame. Forwards
// (REV 0) or backwards. Returns where the playhead stops.
template <int REV>
static __attribute__((noinline)) const short* tk_frames(const short* p, tk_u32& frac, tk_u32 inc_int, tk_u32 inc_frac,
                                                        int& g, int dg, int* w, int n) {
    tk_u32 f = frac;
    int gain = g;
    for (int k = 0; k < n; ++k) {
        int x = p[0], y = REV ? p[-1] : p[1];
        int s = x + (((y - x) * (int)(f >> 1)) >> 15);
        w[k] += (s * (gain >> 7)) >> 14;
        gain += dg;
        f += inc_frac;
        tk_u32 adv = inc_int + (f >> 16);
        f &= 0xFFFFu;
        p = REV ? p - adv : p + adv;
    }
    frac = f;
    g = gain;
    return p;
}

// One head's block into w from frame k0: returns 0 once it has ended.
static int tk_play(TkHead* h, tk_u32 inc_q16, int to, int* w, int k0) {
    tk_u32 inc_int = inc_q16 >> 16, inc_frac = inc_q16 & 0xFFFFu;
    tk_u32 shift = 0;
    while ((1u << shift) < inc_int + 1u) ++shift;
    tk_u32 last = h->frames - 1u;                         // the frames it may stand on: 0 to last - 1 (p[1] is read)
    int g = h->gain << 7, dg = to - h->gain;              // Q21, a 128-frame ramp
    int k = k0;
    const short* d = h->d;
    while (k < TK_FRAMES && h->pos < last) {
        tk_u32 room = (last - 1u - h->pos) >> shift;
        int n = room < (tk_u32)(TK_FRAMES - k) ? (int)room : TK_FRAMES - k;
        if (n < 1) n = 1;
        const short* p = h->reverse ? d + last - h->pos : d + h->pos;
        const short* q = h->reverse ? tk_frames<1>(p, h->frac, inc_int, inc_frac, g, dg, w + k, n)
                                    : tk_frames<0>(p, h->frac, inc_int, inc_frac, g, dg, w + k, n);
        h->pos += (tk_u32)(h->reverse ? p - q : q - p);
        k += n;
    }
    h->gain = g >> 7;
    if (h->pos >= last) return 0;
    return 1;
}

// ---------------------------------------------------------------- a note

static inline void tk_reset(TkVoice* v) {
    for (int i = 0; i < TK_HEADS; ++i) v->head[i].d = 0;
    v->sounding = 0;
    v->dl = v->s1 = v->s2 = v->a1 = v->a2 = v->hp = v->wall = v->held = 0;
    v->comp = 32767;
    v->phase = 0;
    v->quiet = 0;
    v->room_live = 0;
    v->room_at = 0;
    v->room_fill = 0;                                     // the line is read as empty: no word of it is cleared
}

// The frames of `at` (a step's time): milliseconds, or 96ths of a beat at the tape's tempo (period: a 96th in 44.1 kHz
// frames x 2^18, 0 when not known: 90 BPM).
static inline tk_u32 tk_step_frames(tk_u32 at, tk_u32 period) {
    if (at & (tk_u32)TK_AT_MS) return (at & 0x7FFFu) * 88u + (((at & 0x7FFFu) * 13u) >> 6);    // x 88.2
    tk_u32 f96 = period ? period >> 17 : (tk_u32)TK_96TH_AT_90;
    if (f96 < 100u) f96 = 100u;                                                        // 375 BPM at most
    if (f96 > 2000u) f96 = 2000u;                                                      // 27 BPM at least
    return at * f96;
}

// A key struck: velocity 0 to 127; step: the drum's rate for the key (2^27 its own pitch); pan 0 to 32.
static void tk_begin(TkVoice* v, TkShare* sh, const TkSet* set, const int* heard, int key, int velocity, tk_u32 step,
                     tk_u32 period, int pan) {
    // an idle voice starts AGE afresh (LOCKED: the same note sounds the same on any voice, after anything)
    int idle = 1;
    for (int i = 0; i < TK_HEADS; ++i) if (v->head[i].d) idle = 0;
    if (idle) { v->s1 = v->s2 = v->a1 = v->a2 = v->hp = v->held = 0; v->comp = 32767; v->phase = 0; }
    // the voice struck again: what still sounds falls away in 10 ms, what has not started yet never will
    for (int i = 0; i < TK_HEADS; ++i) {
        TkHead* h = &v->head[i];
        if (!h->d) continue;
        if (h->delay) h->d = 0;
        else { h->mul = (tk_u32)TK_CHOKE_MUL; TK_TRACE(TK_T_STRUCK, v, i); }
    }
    v->sounding = 0;
    if (key < 0 || key >= TK_KEYS || set->category < 0 || set->category >= TK_CATEGORIES) return;
    sh->want = (tk_u32)set->category + 1u;              // the loader follows the notes when no page says otherwise
    sh->wanted = sh->wanted + 1u;
    if (set->category != sh->category) return;          // not in memory (yet): silent
    const TkCategory* cat = &TK_CATEGORY[set->category];
    int art_i = cat->keys[key];
    if (art_i < 0) return;
    v->category = set->category;
    v->mode = set->mode;
    v->pan = pan < 0 ? 0 : pan > 32 ? 32 : pan;
    v->quiet = 0;
    if (set->mode != TK_HUMAN) v->clock = 0;
    else v->clock = sh->clock;
    const TkArt* a = &cat->arts[art_i];
    int human = set->mode == TK_HUMAN, var = human ? TK_HUMAN_AMOUNT : 0;
    int si = tk_stretch_index(set->stretch);
    tk_u32 stretch = (tk_u32)TK_STRETCH_RATIO[si], speed = (tk_u32)TK_STRETCH_INV[si];
    tk_u32 late = human ? (tk_u32)((tk_random(sh) * (tk_u32)((var * 706) >> 7)) >> 16) : 0u;  // up to 8 ms
    if (a->gesture) {
        const TkGesture* g = &cat->gestures[a->gesture - 1];
        v->note_damp = 0;
        for (int s = 0; s < g->count; ++s) {
            const TkStep* st = &cat->steps[g->first + s];
            tk_u32 at = tk_step_frames(st->at, period);
            if (stretch != 65536u) at = tk_mulq16(at, stretch);       // STRETCH spaces the steps, and reads each at 1 / it
            at += late;
            if (human && s > 0) {
                int j = tk_spread(sh, (var * 530) >> 7);                           // +-6 ms at 100
                at = (int)at + j > 0 ? (tk_u32)((int)at + j) : 0u;
            }
            tk_u32 gq = st->gain_q12;
            if (human) gq = tk_mulq16(gq, tk_db(tk_spread(sh, (var * 20) >> 7)));    // +-1 dB
            tk_hit(v, sh, set, heard, cat, st->art, s, velocity, step, at, gq, st->cents, speed);
        }
    } else {
        v->note_damp = a->damp;
        tk_hit(v, sh, set, heard, cat, art_i, 0, velocity, step, late, 4096u, 0, 65536u);   // a recorded one: its own
    }
    v->sounding = 1;
}

// The key let go: nothing changes (pack 3). Every articulation TRINKET plays is a finite recording or gesture (a strike,
// a roll, a sweep, a cascade), and plays out whole, however short the press or the sequencer's step; DAMP shortens it.
// The unit keeps the voice while render says it sounds (the base's drum voices: a release only counts an event).
static inline void tk_let_go(TkVoice* v) { (void)v; }

// Cut short by the play mode's group (or taken for another note): gone in 3 ms.
static inline void tk_cut(TkVoice* v) {
    for (int i = 0; i < TK_HEADS; ++i) {
        TkHead* h = &v->head[i];
        if (!h->d) continue;
        if (h->delay) h->d = 0;
        else { h->mul = (tk_u32)TK_CUT_MUL; TK_TRACE(TK_T_CUT, v, i); }
    }
}

// A head about to sound: if TK_SOUNDING_MOST others already sound, the oldest of those not yet falling (a struck
// sound's most decayed) falls away in 40 ms. Its level says nothing of how far its recording has decayed.
static inline void tk_make_room(TkVoice* v, const TkHead* starting) {
    int sounding = 0;
    TkHead* oldest = 0;
    for (int i = 0; i < TK_HEADS; ++i) {
        TkHead* h = &v->head[i];
        if (!h->d || h == starting || h->delay || h->age == 0) continue;
        ++sounding;
        if (!h->mul && (!oldest || h->age > oldest->age)) oldest = h;
    }
    if (sounding >= TK_SOUNDING_MOST && oldest) { oldest->mul = (tk_u32)TK_RETIRE_MUL; TK_TRACE(TK_T_CROWD, v, (int)(oldest - v->head)); }
}

// ---------------------------------------------------------------- the block's chain

// log2(p) in Q16 for p >= 1.
static inline int tk_log2(tk_u32 p) {
    int n = 0;
    while ((p >> n) > 1u) ++n;
    tk_u32 m = n >= 16 ? p >> (n - 16) : p << (16 - n);            // 1.f in Q16
    tk_u32 f = m - 65536u, i = f >> 8, r = f & 255u;
    return (n << 16) + TK_LOG2[i] + (int)((((tk_u32)TK_LOG2[i + 1] - (tk_u32)TK_LOG2[i]) * r) >> 8);
}

// AGE's first pass, frames k0 to k1: the compressor's gain g (Q22) stepping dg a frame, the drive into tanh with its
// bias, made up, the sample and hold, the low bits dropped. Its own pass, so that its values stay in the registers.
struct TkAge { int d, b, m; tk_u32 step; int keep, half, rest, held; tk_u32 ph; };
static __attribute__((noinline)) void tk_age_sampler(TkAge* a, int* w, int k0, int k1, int g, int dg) {
    const short* zero = TK_TANH + 512;
    int d = a->d, b = a->b, m = a->m, keep = a->keep, half = a->half, rest = a->rest, held = a->held;
    tk_u32 ph = a->ph, step = a->step;
    for (int k = k0; k < k1; ++k) {
        int x = tk_clamp16(w[k]);
        x = (x * (g >> 7)) >> 15;
        g += dg;
        int u = ((x * d) >> 8) + b;                       // Q15; the table spans -4 to 4 (-131072 to 131071)
        u = u > 131071 ? 131071 : u < -131072 ? -131072 : u;
        const short* t = zero + (u >> 8);
        int y = t[0] + (((t[1] - t[0]) * (u & 255)) >> 8) - rest;
        y = (y * m) >> 12;
        ph += step;                                       // the sample and hold
        if (ph >= 65536u) { ph -= 65536u; held = (y + half) & keep; }
        w[k] = held;
    }
    a->held = held;
    a->ph = ph;
}

// AGE's second pass, the whole block: the mid colour, the reconstruction's two low pass poles, the high pass.
static __attribute__((noinline)) void tk_age_colour(TkVoice* v, int* w, int lp, int hpc, int mid) {
    int s1 = v->s1, s2 = v->s2, a1 = v->a1, a2 = v->a2, hp = v->hp;
    for (int k = 0; k < TK_FRAMES; ++k) {
        int y = w[k];
        s1 += ((y - s1) * TK_MID_LOW) >> 15;
        s2 += ((y - s2) * TK_MID_HIGH) >> 15;
        y += ((s2 - s1) * mid) >> 12;
        y = tk_clamp16(y);
        a1 += ((y - a1) * lp) >> 15;
        a2 += ((a1 - a2) * lp) >> 15;
        hp += ((a2 - hp) * hpc) >> 15;
        w[k] = a2 - hp;
    }
    v->s1 = s1; v->s2 = s2; v->a1 = a1; v->a2 = a2; v->hp = hp;
}

// AGE, in place: a sampler of the records' era, per category (trinket_tables.h, AGE_PROFILE). The block's peak sets
// the compressor's gain (instant down, 60 ms back up), ramped across the block; then the drive into tanh with a bias,
// made up; a sample and hold at a lower rate (nothing filtered before it: the fold-down is the grit); the low bits
// dropped; the mid colour; the reconstruction's two low pass poles; a high pass.
static __attribute__((noinline)) void tk_age(TkVoice* v, int* w, int age) {
    const int ci = 21 * v->category;
    int d = tk_at(TK_AGE_DRIVE + ci, age), b = tk_at(TK_AGE_BIAS, age);
    int m = (tk_at(TK_AGE_MAKEUP + ci, age) * tk_at(TK_AGE_LEVEL + ci, age)) >> 12;
    int lp = tk_at(TK_AGE_LP + ci, age), hpc = tk_at(TK_AGE_HP + ci, age), mid = tk_at(TK_AGE_MID, age);
    tk_u32 step = (tk_u32)tk_at(TK_AGE_HOLD + ci, age);
    int drop = TK_AGE_DROP[ci + ((age * 13108) >> 16)];
    int keep = -(1 << drop), half = drop ? 1 << (drop - 1) : 0;
    // the compressor: this block's peak against the threshold
    int peak = 0;
    for (int k = 0; k < TK_FRAMES; ++k) {
        int a = w[k] < 0 ? -w[k] : w[k];
        peak = a > peak ? a : peak;
    }
    int target = 32767, slope = tk_at(TK_AGE_SLOPE + ci, age);
    if (peak > TK_COMP_T && slope) {
        int over = tk_log2((tk_u32)peak) - tk_log2((tk_u32)TK_COMP_T);              // octaves over, Q16
        if (over > 4 << 16) over = 4 << 16;
        target = (int)(tk_exp2(-((over * slope) >> 12)) >> 1);                     // Q15
    }
    int g0 = v->comp, g1 = target < g0 ? target : g0 + (((target - g0) * TK_COMP_RELEASE + 32767) >> 15);   // reaches it
    v->comp = g1;
    const short* zero = TK_TANH + 512;                    // tanh(0)
    TkAge a = {d, b, m, step, keep, half, zero[b >> 8], v->held, v->phase};
    if (g1 < g0) {                                        // down: over the first 16 frames (0.18 ms), then held
        tk_age_sampler(&a, w, 0, 16, g0 << 7, (g1 - g0) * 8);
        tk_age_sampler(&a, w, 16, TK_FRAMES, g1 << 7, 0);
    } else tk_age_sampler(&a, w, 0, TK_FRAMES, g0 << 7, g1 - g0);                  // up: across the block
    v->held = a.held;
    v->phase = a.ph;
    tk_age_colour(v, w, lp, hpc, mid);
}

// DAMP's low pass, in place.
static __attribute__((noinline)) void tk_damp_lp(TkVoice* v, int* w, int a) {
    int s = v->dl;
    for (int k = 0; k < TK_FRAMES; ++k) {
        s += ((tk_clamp16(w[k]) - s) * a) >> 15;
        w[k] = s;
    }
    v->dl = s;
}

// One reflection over the block: 64 steps of the line from `from` (round its end), times its gain, into acc (or over
// it, for the first).
static_assert((int)TK_ROOM_LATE >= TK_FRAMES / 2, "the late tap lies behind the block");
// Steps before `valid` read a part of the line not written since it was last empty: they read 0, as a cleared line.
static __attribute__((noinline)) void tk_room_tap(const short* line, tk_u32 from, short gain, int* acc, int first, int valid) {
    int n = (int)((tk_u32)TK_ROOM_LINE - from);
    if (n > TK_FRAMES / 2) n = TK_FRAMES / 2;
    if (valid > TK_FRAMES / 2) valid = TK_FRAMES / 2;
    const short* p = line + from;                         // 16 x 16 products: the line's words and a Q15 gain
    if (first) for (int j = 0; j < valid; ++j) acc[j] = 0;
    int a = valid < n ? n : valid;
    if (first) {
        for (int j = valid; j < n; ++j) acc[j] = p[j] * gain;
        for (int j = a; j < TK_FRAMES / 2; ++j) acc[j] = line[j - n] * gain;
    } else {
        for (int j = valid; j < n; ++j) acc[j] += p[j] * gain;
        for (int j = a; j < TK_FRAMES / 2; ++j) acc[j] += line[j - n] * gain;
    }
}

// The first step of the block whose read `delay` steps back lands on a part of the line written since it was empty.
static inline int tk_room_valid(tk_u32 fill, tk_u32 delay) { return fill >= delay ? 0 : (int)(delay - fill); }

// The room's two sides at SPACE's level, in place.
static __attribute__((noinline)) void tk_room_wet(int* rl, int* rr, int wet) {
    for (int j = 0; j < TK_FRAMES / 2; ++j) {
        rl[j] = ((rl[j] >> 15) * wet) >> 15;
        rr[j] = ((rr[j] >> 15) * wet) >> 15;
    }
}

// The out words: each frame panned (16 x 16 products: the frame held to 16 bits, a Q15 gain) plus the room's step.
static __attribute__((noinline)) void tk_room_out(const int* w, const int* rl, const int* rr, int* out, short pl, short pr) {
    for (int j = 0; j < TK_FRAMES / 2; ++j) {             // two frames a step of the room
        int l = rl[j], r = rr[j];
        short x0 = (short)tk_clamp16(w[0]), x1 = (short)tk_clamp16(w[1]);
        out[0] = (int)((tk_u32)tk_clamp16(((x0 * pl) >> 15) + l) << 16);
        out[1] = (int)((tk_u32)tk_clamp16(((x0 * pr) >> 15) + r) << 16);
        out[2] = (int)((tk_u32)tk_clamp16(((x1 * pl) >> 15) + l) << 16);
        out[3] = (int)((tk_u32)tk_clamp16(((x1 * pr) >> 15) + r) << 16);
        w += 2;
        out += 4;
    }
}

// The out words: the dry block panned, plus (SPACE) the room's two sides. Returns the room's loudest frame.
static __attribute__((noinline)) int tk_out(TkVoice* v, const int* w, int* out, int space, int* sh_room_l, int* sh_room_r) {
    int pl = TK_PAN[v->pan], pr = TK_PAN[32 - v->pan];
    if (!space) {
        for (int k = 0; k < TK_FRAMES; ++k) {
            int x = tk_clamp16(w[k]);
            out[2 * k] = (int)((tk_u32)tk_clamp16((x * pl) >> 15) << 16);
            out[2 * k + 1] = (int)((tk_u32)tk_clamp16((x * pr) >> 15) << 16);
        }
        return 0;
    }
    int wet = tk_at(TK_SPACE_WET, space), dry = tk_at(TK_SPACE_DRY, space), fb = tk_at(TK_SPACE_FEEDBACK, space);
    pl = (pl * dry) >> 15;
    pr = (pr * dry) >> 15;
    short* line = v->line;
    tk_u32 at = v->room_at, mask = (tk_u32)TK_ROOM_LINE - 1u;
    // the reflections: every tap lies further back than this block's 64 steps, so none reads what the block writes,
    // and each is summed over the whole block from its stretch of the line (one or two runs, round its end)
    int* rl = sh_room_l;
    int* rr = sh_room_r;
    tk_u32 fill = v->room_fill;
    for (int i = 0; i < TK_ROOM_TAPS; ++i) {
        tk_room_tap(line, (at - (tk_u32)TK_ROOM_LEFT[i]) & mask, (short)TK_ROOM_GAIN[i], rl, i == 0,
                    tk_room_valid(fill, (tk_u32)TK_ROOM_LEFT[i]));
        tk_room_tap(line, (at - (tk_u32)TK_ROOM_RIGHT[i]) & mask, (short)TK_ROOM_GAIN[i], rr, i == 0,
                    tk_room_valid(fill, (tk_u32)TK_ROOM_RIGHT[i]));
    }
    // the walls and the late path, a step at a time (the late tap too lies further back than the block)
    int wall = v->wall, most = 0;
    for (int j = 0; j < TK_FRAMES / 2; ++j) {
        int x = (tk_clamp16(w[2 * j]) + tk_clamp16(w[2 * j + 1])) >> 1;
        tk_u32 p = (at + (tk_u32)j) & mask;
        int late = fill + (tk_u32)j >= (tk_u32)TK_ROOM_LATE ? line[(p - (tk_u32)TK_ROOM_LATE) & mask] : 0;
        wall += ((x + ((late * fb) >> 15) - wall) * TK_ROOM_WALL) >> 15;
        line[p] = (short)tk_clamp16(wall);
        int al = wall < 0 ? -wall : wall;
        most = al > most ? al : most;
    }
    tk_room_wet(rl, rr, wet);
    tk_room_out(w, rl, rr, out, (short)pl, (short)pr);
    at = (at + (tk_u32)(TK_FRAMES / 2)) & mask;
    v->room_fill = fill + (tk_u32)(TK_FRAMES / 2) < (tk_u32)TK_ROOM_LINE ? fill + (tk_u32)(TK_FRAMES / 2) : (tk_u32)TK_ROOM_LINE;
    v->room_at = at;
    v->wall = wall;
    return most;
}

// One block of the voice into out (2 x 128 words, left and right, Q1.31). Returns 0 once it has ended.
static int tk_block(TkVoice* v, TkShare* sh, const int* heard, int* out) {
    int* w = sh->fx;
    int idle = 1;                                         // nothing to play and no room still sounding: silence at once
    for (int i = 0; i < TK_HEADS; ++i) if (v->head[i].d) idle = 0;
    if (idle && !(v->room_live && tk_knob(heard[TK_SPACE]))) {
        for (int k = 0; k < 2 * TK_FRAMES; ++k) out[k] = 0;
        v->sounding = 0;
        v->loudest = 0;
        return 0;
    }
    for (int k = 0; k < TK_FRAMES; ++k) w[k] = 0;
    // the shared clock; LOCKED's own runs from the note
    v->clock += 1u;
    if (v->mode == TK_HUMAN && (int)(v->clock - sh->clock) > 0) sh->clock = v->clock;
    int age = tk_knob(heard[TK_AGE]), damp = tk_knob(heard[TK_DAMP]), space = tk_knob(heard[TK_SPACE]);
    // PITCH and AGE's wobble, for every head this block
    int cents = 100 * TK_SEMI_OF[tk_knob(heard[TK_PITCH])];          // whole semitones (pack 4)
    if (age) {
        tk_u32 c = v->clock;
        int s = (19661 * TK_SINE[(c * 3428183u) >> 24] + 13107 * TK_SINE[(c * 5796746u) >> 24]) >> 15;   // Q15
        cents += (tk_at(TK_AGE_WOBBLE + 21 * v->category, age) * s) >> 19;   // (cents x 16) x Q15 >> 19
    }
    tk_u32 ratio = tk_cents(cents);
    int any = 0;
    tk_u32 loudest = 0;
    for (int i = 0; i < TK_HEADS; ++i) {
        TkHead* h = &v->head[i];
        if (!h->d) continue;
        int gone = h->gen != sh->gen;                    // its bank is about to be written over (the loader waits
                                                         // TK_QUIET_MS first): one more block, falling to 0, then never again
        if (h->delay >= (tk_u32)TK_FRAMES) { h->delay -= (tk_u32)TK_FRAMES; any = 1; continue; }
        int k0 = (int)h->delay;
        h->delay = 0;
        int begins = h->age == 0;
        if (begins) { tk_make_room(v, h); TK_TRACE(TK_T_START, v, i); }
        if (gone && begins) { h->d = 0; continue; }                        // not begun: never
        int to = gone ? 0 : tk_head_gain(h, v->category, damp);
        if (begins && h->risen >= 65536u) h->gain = to;                     // the attack as recorded: no ramp
        tk_u32 inc = tk_mulq16(h->base_q16, ratio);
        int played = tk_play(h, inc, to, w, k0);
        if (!played || h->env < 8 || gone) {                                // ended, 72 dB down, or gone
            TK_TRACE(gone ? TK_T_GONE : !played ? TK_T_END : TK_T_QUIET, v, i);
            h->d = 0;
            continue;
        }
        if ((tk_u32)h->gain > loudest) loudest = (tk_u32)h->gain;
        h->age += 1u;
        any = 1;
    }
    // DAMP's low pass, then AGE
    int dv = tk_knob(damp + v->note_damp);
    if (dv > 0) {
        int a = TK_DAMP_LP[21 * v->category + ((dv * 13108) >> 16)];
        if (a < 32767) tk_damp_lp(v, w, a);
    }
    if (age) tk_age(v, w, age);
    // out, and the room
    if (space && !v->room_live) {                                         // the line may hold an old tail: it is read
        v->room_fill = 0;                                                 // as empty (as cleared) until written again
        v->wall = 0;
        v->room_live = 1;
    }
    if (!space) v->room_live = 0;
    int most = tk_out(v, w, out, space, sh->room_l, sh->room_r);
    if (any) v->quiet = 0;
    else if (!space || most < 2) v->quiet += 1u;
    else v->quiet = 0;
    v->sounding = any || (space && v->quiet < (tk_u32)TK_QUIET_BLOCKS);
    v->loudest = loudest;
    return v->sounding;
}

#endif
