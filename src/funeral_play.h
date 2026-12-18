// FUNERAL, phase 2: the sample playback core.
//
// This header holds everything `funeral_render` does to one voice's block, and nothing that touches the base or the
// firmware. It includes no other header, so the same code compiles for the unit (included by funeral.cpp) and for a
// host test (examples/funeral/tests/funeral_host_test.cpp).
//
// Rules this code keeps, because it runs on the audio thread: no division, no 64-bit arithmetic, no floating point,
// no calls into the base or the firmware, no loops other than over the block's frames, and only a few words of stack.
// Every boundary case below is handled by a fixed number of steps (no loop that repeats until a position is valid).
//
// Fixed-point formats used below:
//   Q15     a gain where 32768 is unity (UNITY)
//   32.32   a playhead or increment split into a whole number of source frames (`pos`, `inc_int`) and a 32-bit
//           fraction of a frame (`frac`, `inc_frac`)
//   Q1.31   the engine's output words: a 16-bit sample shifted up by 16
//
// Phase 2 adds a playback region (START, LENGTH), reverse playback (LENGTH below 0), three loop modes (LOOP) and
// tuning (TUNE). With the defaults (START 0, LENGTH +1000, LOOP off, TUNE 0) fn_render produces exactly what phase
// 1.1 produced, sample for sample, for every pitch up to FN_INC_MOST (the host test compares the two).

#ifndef FUNERAL_PLAY_H
#define FUNERAL_PLAY_H

// Phase 4.1: where the audio path's tables are placed. Empty here and on the computer, so it changes nothing;
// funeral_audio.cpp defines it before including the headers, to put every table the render reads into the audio
// unit's own section, ahead of all display code (README, "Audio placement (phase 4.1)"). It changes no value.
#ifndef FN_AUDIO_TABLE
#define FN_AUDIO_TABLE
#endif

typedef unsigned int fn_u32;

enum {
    FN_FRAMES = 128,            // frames in one render block (the base always hands 128)
    FN_UNITY = 32768,           // Q15 unity gain
    FN_RAMP = 128,              // Q15 change per output frame of the drop fade: 256 frames, about 2.9 ms at 88,200 Hz
    FN_TAIL = 128,              // output frames over which an abandoned playhead fades: about 1.45 ms
    FN_END_FADE = 64,           // source frames over which a one-shot region's last part fades to silence
    FN_REGION_LEAST = 32,       // the shortest region, in source frames (shorter only when the whole sample is)
    FN_INC_MOST = 32            // the most source frames the playhead moves per output frame (pitch held above it)
};
static const fn_u32 FN_STEREO_BIT = 0x80000000u;      // the stereo flag in FuneralShared::info

// Phase 3.0.3, the extreme-pitch loop crossfade. A loop's wrap (LOOP forward, in either direction; ping-pong turns
// without a crossfade) that begins while the block's increment is FN_FAST_INC source frames per output frame or more
// crossfades over FN_TAIL_FAST output frames instead of FN_TAIL. Every other fade (a retrigger's, a region move's, at any
// pitch) keeps FN_TAIL. It is the same straight-line crossfade, faster: every tail starts at tail_left = FN_TAIL and
// sounds at tail_left << 8 (unity, falling), and a short one counts down FN_TAIL_FAST_STEP a frame instead of 1, so its
// gain falls by 1024 a frame instead of 256 and the playhead's fade-in ((FN_TAIL - tail_left) << 8) rises as fast.
enum {
    FN_FAST_INC = 8,            // source frames per output frame (the block's increment, 8.0 exactly) from which...
    FN_TAIL_FAST = 32,          // ...a loop's wrap crossfades over 32 output frames: about 0.36 ms at 88,200 Hz
    FN_TAIL_FAST_STEP = 4       // tail_left's count down a frame in such a crossfade: FN_TAIL / FN_TAIL_FAST
};
static_assert((int)FN_TAIL_FAST * (int)FN_TAIL_FAST_STEP == (int)FN_TAIL,
              "a short crossfade counts FN_TAIL down in FN_TAIL_FAST frames");
static_assert((int)FN_FAST_INC <= (int)FN_INC_MOST, "the threshold is inside the pitch range");

// The events a block reports (the values of OP1F_VOICE_BEGINS, OP1F_VOICE_ENDS and OP1F_VOICE_FRESH in
// module/build_r6e_card.h; funeral.cpp checks they agree).
enum { FN_BEGINS = 1, FN_ENDS = 2, FN_FRESH = 4 };

// The parameters, in the engine's own units (the recipe's ranges).
enum {
    FN_START_MOST = 1000,       // START: 0 to 1000, thousandths of the sample, default 0
    FN_LENGTH_MOST = 1000,      // LENGTH: -1000 to +1000, thousandths of what follows START; below 0 reverse; default +1000
    FN_LOOP_OFF = 0,            // LOOP: 0 off (one shot), default
    FN_LOOP_FORWARD = 1,        //       1 the region repeats in the note's direction
    FN_LOOP_PINGPONG = 2,       //       2 the direction turns at each end of the region
    FN_TUNE_MOST = 12           // TUNE: -12 to +12 semitones, default 0
};

// One block's parameter values, as render reads them (funeral.cpp fills it from the block's `values`).
struct FuneralParams {
    int start, length, loop, tune;
    fn_u32 level;               // Q15 output level, 0 to FN_UNITY
};

static inline void fn_default_params(FuneralParams* p) {
    p->start = 0;
    p->length = FN_LENGTH_MOST;
    p->loop = FN_LOOP_OFF;
    p->tune = 0;
    p->level = FN_UNITY;
}

// ---------------------------------------------------------------- the pitch
//
// The firmware hands each block a `step`: the phase increment per output frame at the note's frequency, where 2^32 is
// one cycle (frequency = step x 88,200 / 2^32). A sample recorded at SOURCE_RATE plays at its original pitch on the
// root note. For a note of frequency f, the playhead must advance (f / f_root) x (SOURCE_RATE / 88,200) source frames
// per output frame. Substituting f = step x 88,200 / 2^32, the 88,200 cancels:
//
//     increment = step x SOURCE_RATE / (2^32 x f_root)        source frames per output frame
//
// As a 32.32 number that is step x (SOURCE_RATE / f_root), so FN_PITCH_Q22 holds SOURCE_RATE / f_root in Q22 and the
// increment is (step x FN_PITCH_Q22) >> 22, worked out with 32-bit multiplies (fn_mul_64).
//
// THE TWO ASSUMPTIONS, kept here and nowhere else:
//   SOURCE_RATE = 44,100 frames a second. The repository does not state the sample buffer's rate. The evidence for
//                 44,100 is that the buffer's documented room (264,600 stereo frames, 529,200 mono) is exactly 6 s
//                 and 12 s at that rate, and that the base counts tempo in frames at 44,100 Hz. The root-pitch hardware
//                 test passed (2026-11-30), which agrees with it.
//   f_root      = C4, 261.6256 Hz (MIDI note 60, A4 = 440 Hz). This is a design choice: the key that plays the
//                 sample at its original pitch. The base documents A4's step as 21,426,141, which fixes the tuning.
//
// FN_PITCH_Q22 = round(44,100 / 261.6255653 x 2^22) = 706,998,210. To change either assumption, recompute this one
// constant and FN_TUNE_Q22 (the host test checks both against the formula).
enum { FN_SOURCE_RATE = 44100 };                     // the assumed rate, also used to show a sample's length in seconds
enum { FN_STEP_C4 = 12740059 };                       // step of C4 at 88,200 Hz, for tests and documentation
static const fn_u32 FN_PITCH_Q22 = 706998210u;

// TUNE: the pitch constant for each semitone from -12 to +12, round(FN_PITCH_Q22 x 2^(k/12)). Entry 12 (TUNE 0) is
// FN_PITCH_Q22 itself, so TUNE 0 is the hardware-tested phase 1.1 pitch exactly. The largest entry is below 2^31, so
// the product with any step stays inside 63 bits (fn_mul_64) and the increment's whole part inside 9 bits.
static const fn_u32 FN_TUNE_Q22[2 * FN_TUNE_MOST + 1] FN_AUDIO_TABLE = {
    353499105u, 374519256u, 396789330u, 420383651u, 445380964u,
    471864694u, 499923229u, 529650211u, 561144851u, 594512261u,
    629863799u, 667317450u, 706998210u, 749038511u, 793578659u,
    840767302u, 890761927u, 943729388u, 999846457u, 1059300422u,
    1122289703u, 1189024521u, 1259727598u, 1334634899u, 1413996420u,
};

// The full 64-bit product of two 32-bit numbers, as two words, by 16-bit halves: 32-bit multiplies only.
static inline void fn_mul_64(fn_u32 a, fn_u32 b, fn_u32* hi, fn_u32* lo) {
    fn_u32 al = a & 0xffffu, ah = a >> 16, bl = b & 0xffffu, bh = b >> 16;
    fn_u32 ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    fn_u32 mid = (ll >> 16) + (lh & 0xffffu) + (hl & 0xffffu);    // at most 3 x 0xffff: no overflow
    *lo = (mid << 16) | (ll & 0xffffu);
    *hi = hh + (lh >> 16) + (hl >> 16) + (mid >> 16);
}

// The playhead's increment for one block at TUNE 0 and with no limit (phase 1.1's function, kept for its tests).
static inline void fn_increment(fn_u32 step, fn_u32* inc_int, fn_u32* inc_frac) {
    fn_u32 hi, lo;
    fn_mul_64(step, FN_PITCH_Q22, &hi, &lo);
    *inc_int = hi >> 22;
    *inc_frac = (hi << 10) | (lo >> 22);
}

// The playhead's increment for one block: (step x FN_TUNE_Q22[tune]) >> 22, as 32.32, held to FN_INC_MOST source
// frames per output frame. The firmware's pitch bend and glide are already in `step`; TUNE multiplies on top of them.
static inline void fn_increment_tuned(fn_u32 step, int tune, fn_u32* inc_int, fn_u32* inc_frac) {
    if (tune < -FN_TUNE_MOST) tune = -FN_TUNE_MOST;
    if (tune > FN_TUNE_MOST) tune = FN_TUNE_MOST;
    fn_u32 hi, lo;
    fn_mul_64(step, FN_TUNE_Q22[tune + FN_TUNE_MOST], &hi, &lo);
    *inc_int = hi >> 22;
    *inc_frac = (hi << 10) | (lo >> 22);
    if (*inc_int >= (fn_u32)FN_INC_MOST) {         // 6 octaves above the root at TUNE 0: far past any key
        *inc_int = FN_INC_MOST;
        *inc_frac = 0;
    }
}

// ---------------------------------------------------------------- the region
//
// START picks the region's first frame as thousandths of the sample. LENGTH picks its length as thousandths of what
// follows START (so +1000 always reaches the sample's end), and its sign picks the direction: 0 and above forward,
// below 0 reverse. A region is never shorter than FN_REGION_LEAST frames (or the whole sample, when that is shorter),
// so LENGTH 0 plays forward over FN_REGION_LEAST frames: crossing zero goes through the shortest region and turns the
// direction. START is held back so that a region of the least length still fits: rs + rl <= frames always.

struct FuneralRegion {
    fn_u32 rs, re, rl;          // first frame, one past the last, length (re = rs + rl, 1 <= rl, re <= frames)
    fn_u32 reverse;             // 1 when LENGTH is below 0
};

// floor(x x thousandths / 1000) exactly, by a multiply (no division): y = x x thousandths fits in 32 bits for every
// sample (529,200 x 1000 < 2^30), and y / 1000 is y x ceil(2^41 / 1000) >> 41, which is exact for every y below 2^32
// (the reciprocal's error, y x 0.448 / 2^41, stays under 1/1000).
static inline fn_u32 fn_thousandths(fn_u32 x, fn_u32 thousandths) {
    fn_u32 hi, lo;
    fn_mul_64(x * thousandths, 2199023256u, &hi, &lo);
    return hi >> 9;
}

// The region of a sample of `frames` frames (rl 0 when `frames` is 0).
static inline void fn_region(fn_u32 frames, int start, int length, FuneralRegion* r) {
    r->reverse = length < 0 ? 1u : 0u;
    r->rs = r->re = r->rl = 0;
    if (frames == 0) return;
    if (start < 0) start = 0;
    if (start > FN_START_MOST) start = FN_START_MOST;
    fn_u32 mag = (fn_u32)(length < 0 ? -length : length);
    if (mag > (fn_u32)FN_LENGTH_MOST) mag = FN_LENGTH_MOST;
    fn_u32 least = frames < (fn_u32)FN_REGION_LEAST ? frames : (fn_u32)FN_REGION_LEAST;
    fn_u32 rs = fn_thousandths(frames, (fn_u32)start);
    if (rs > frames - least) rs = frames - least;
    fn_u32 left = frames - rs;                      // at least `least`
    fn_u32 rl = fn_thousandths(left, mag);
    if (rl < least) rl = least;
    if (rl > left) rl = left;
    r->rs = rs;
    r->rl = rl;
    r->re = rs + rl;
}

// ---------------------------------------------------------------- the shared sample, one per synth slot
//
// Written only by the frame callback (display thread), read only by render (audio thread). Every member is a single
// aligned word. The writer clears `info` first and sets it last (fn_publish), and render reads `info` first, so a
// render that runs part-way through a publish sees `info` 0 and plays silence; it never pairs a new length with an
// old address. `gen` changes on every publish, so a voice that started on one sample stops when another replaces it.
struct FuneralShared {
    const short* volatile data;   // 16-bit PCM, interleaved left/right when stereo; 0 when there is none
    volatile fn_u32 info;         // frames | FN_STEREO_BIT when stereo; 0: no sample to play
    volatile fn_u32 gen;          // changes whenever data or info is published again
    volatile fn_u32 quiet;        // not 0 while a drop is about to run or running: voices fade out
};

// A render's copy of its slot's sample, read once at the start of the block.
struct FuneralSource {
    const short* data;
    fn_u32 frames, stereo, gen, quiet;
};

static inline void fn_snapshot(const FuneralShared* s, FuneralSource* out) {
    fn_u32 info = s->info;                                // first: 0 while a publish is under way
    out->data = s->data;
    out->gen = s->gen;
    out->quiet = s->quiet;
    out->frames = info & ~FN_STEREO_BIT;
    out->stereo = (info & FN_STEREO_BIT) ? 1u : 0u;
    if (out->data == 0) out->frames = 0;
}

// The display thread's write. `frames` 0 (or data 0) publishes "no sample".
static inline void fn_publish(FuneralShared* s, const short* data, fn_u32 frames, fn_u32 stereo) {
    s->info = 0;
    s->gen = s->gen + 1u;
    s->data = data;
    s->info = (data != 0 && frames != 0) ? ((frames & ~FN_STEREO_BIT) | (stereo ? FN_STEREO_BIT : 0u)) : 0u;
}

// ---------------------------------------------------------------- what to publish (display thread)
//
// What the frame callback learned about one slot this frame, from op1f_riding and op1f_sample_get (copied field by
// field, so this header needs nothing of the base's). `ok` is 0 when the slot does not ride FUNERAL or the read failed.
struct FuneralSeen {
    fn_u32 ok;
    const short* data;
    fn_u32 stereo, room, dropped, ticket, done;
};

// The sample a slot should publish: none while the slot is not ours, while its buffer is being written (a drop queued
// or running, `ticket`, or the pack's own drop in flight, `own_ticket`), or while `dropped` is 0 (nothing dropped, a
// sound loaded since, or the base still putting a kept cut back after a start). Otherwise `dropped` frames, held to
// `room`. No ticket of the pack's is needed: a cut the base put back after a start is published the frame `dropped`
// turns non-zero, exactly as a fresh drop is. The playback parameters play no part here.
static inline void fn_wanted(const FuneralSeen* g, fn_u32 own_ticket, const short** data, fn_u32* frames, fn_u32* stereo) {
    *data = 0;
    *frames = 0;
    *stereo = 0;
    if (!g->ok || g->ticket != 0 || own_ticket || g->data == 0) return;
    fn_u32 n = g->dropped < g->room ? g->dropped : g->room;
    if (n == 0) return;
    *data = g->data;
    *frames = n;
    *stereo = g->stereo ? 1u : 0u;
}

// Whether the slot must be published again: what it should hold differs from what it holds, or a drop ended there since
// the last publish (`done` moved: the same length may hold a new cut). An unchanged slot is never republished, so a held
// note keeps playing.
static inline fn_u32 fn_changed(const FuneralShared* s, const short* data, fn_u32 frames, fn_u32 stereo, fn_u32 done, fn_u32 seen_done) {
    fn_u32 info = s->info;
    fn_u32 now_frames = info & ~FN_STEREO_BIT, now_stereo = (info & FN_STEREO_BIT) ? 1u : 0u;
    if (frames != now_frames || done != seen_done) return 1u;
    if (frames == 0) return 0u;
    return stereo != now_stereo || data != s->data ? 1u : 0u;
}

// ---------------------------------------------------------------- one voice

struct FuneralVoice {
    fn_u32 pos, frac;             // the playhead: source frame and its 32-bit fraction
    fn_u32 sounding;              // 1 while the playhead is inside the region
    fn_u32 gen;                   // FuneralShared::gen when the note began
    fn_u32 gain;                  // Q15 drop fade, FN_UNITY when not fading
    fn_u32 dir;                   // 0 forward, 1 reverse: LENGTH's sign when the note began, turned by ping-pong
    fn_u32 tail_pos, tail_frac;   // an abandoned playhead, fading out (after a retrigger, a loop's wrap, a jump)
    fn_u32 tail_left;             // output frames of that fade still to go; 0: no tail
    fn_u32 tail_gain;             // Q15: the drop fade's gain when the tail began, so a faded note never comes back
    fn_u32 tail_dir;              // the tail's direction
    fn_u32 tail_hold;             // 1: the tail holds at the sample's edge (a boundary tail); 0: it fades out there
    fn_u32 tail_step;             // phase 3.0.3: tail_left's count down a frame: 1 (FN_TAIL frames), or FN_TAIL_FAST_STEP
                                  // (FN_TAIL_FAST frames: a loop's wrap at extreme pitch); chosen when the tail begins
    fn_u32 fades, fast_fades;     // phase 3.0.3, for the log only: loop wraps' crossfades begun at FN_TAIL and at
                                  // FN_TAIL_FAST frames (counted up, never reset; no sound depends on them)
};

static inline int fn_clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

// The frame at `pos` + `frac`, linearly interpolated toward the next frame. `pos` must be below `frames`; at the last
// frame there is no next one, so it is held. Reads only indices below `frames` (x2 when stereo).
static inline void fn_read(const FuneralSource* s, fn_u32 pos, fn_u32 frac, int* left, int* right) {
    fn_u32 next = pos + 1u < s->frames ? pos + 1u : pos;
    int f = (int)(frac >> 17);                            // Q15: (b - a) x f stays inside 32 bits
    if (s->stereo) {
        const short* a = s->data + (pos << 1);
        const short* b = s->data + (next << 1);
        *left = a[0] + (((b[0] - a[0]) * f) >> 15);
        *right = a[1] + (((b[1] - a[1]) * f) >> 15);
    } else {
        int a = s->data[pos], b = s->data[next];
        *left = *right = a + (((b - a) * f) >> 15);
    }
}

// ---------------------------------------------------------------- phase 3.0.1: reading frames with reuse
//
// The same interpolation as fn_read, value for value, but the two frames it reads (`pos` and the next) are kept, so a
// following read of the same or the next frame takes them from registers instead of sample memory. At pitches below
// about one source frame per output frame (C5 and down at TUNE 0) most reads then cost one frame or none. The kept
// frames live only for one block (render's own locals): the sample cannot change under them, since a block reads one
// published sample (fn_snapshot) and a sample being written is never published.
//
// A stereo frame (left, right: two 16-bit words) is read as one 32-bit word when the sample's address is a multiple of
// 4, which is checked once a block; otherwise as two 16-bit words. Blackfin and the test host are both little-endian:
// the first (left) word is the low half. The 32-bit read goes through a may_alias type, so it does not break C++'s
// aliasing rules (GCC and Clang both support the attribute).
typedef fn_u32 __attribute__((may_alias, aligned(4))) fn_u32_alias;

struct FnFrames {
    fn_u32 ia, ib;                // the frames kept (0xffffffff: none; every frame index is below 2^20)
    int al, ar, bl, br;           // their left and right values (right = left for a mono sample)
    fn_u32 wide;                  // 1: stereo frames are read as one aligned 32-bit word
};

static inline void fn_frames_begin(FnFrames* c, const FuneralSource* s) {
    c->ia = c->ib = 0xffffffffu;
    c->al = c->ar = c->bl = c->br = 0;
    c->wide = s->stereo && ((unsigned long)s->data & 3ul) == 0 ? 1u : 0u;
}

static inline void fn_frame_load(const FuneralSource* s, const FnFrames* c, fn_u32 i, int* l, int* r) {
    if (!s->stereo) {
        *l = *r = s->data[i];
    } else if (c->wide) {
        fn_u32 w = ((const fn_u32_alias*)s->data)[i];
        *l = (int)(fn_u32)(w << 16) >> 16;          // the low half, sign-extended (implementation-defined conversion and
        *r = (int)w >> 16;                          // arithmetic right shift, as GCC and Clang define them)
    } else {
        *l = s->data[i << 1];
        *r = s->data[(i << 1) + 1u];
    }
}

// fn_read's result for `pos` + `frac`, reusing the kept frames where it can.
static inline void fn_read_kept(const FuneralSource* s, FnFrames* c, fn_u32 pos, fn_u32 frac, int* left, int* right) {
    fn_u32 next = pos + 1u < s->frames ? pos + 1u : pos;
    int al, ar, bl, br;
    if (pos == c->ia) { al = c->al; ar = c->ar; }
    else if (pos == c->ib) { al = c->bl; ar = c->br; }
    else fn_frame_load(s, c, pos, &al, &ar);
    if (next == pos) { bl = al; br = ar; }
    else if (next == c->ib) { bl = c->bl; br = c->br; }
    else if (next == c->ia) { bl = c->al; br = c->ar; }
    else fn_frame_load(s, c, next, &bl, &br);
    c->ia = pos; c->al = al; c->ar = ar;
    c->ib = next; c->bl = bl; c->br = br;
    int f = (int)(frac >> 17);
    *left = al + (((bl - al) * f) >> 15);
    *right = s->stereo ? ar + (((br - ar) * f) >> 15) : *left;
}

// How many output frames from now are certain to need none of the per-frame cases: no boundary of the region crossed,
// no one-shot fade, no turn, so that each is a read, a gain and a move. Shifts only: the step is at most inc_int + 1
// frames, so with 2^sh >= inc_int + 1 every (d >> sh) frames advance fewer than d source frames.
//   forward: until the position after the move reaches `limit`: the region's end (loop), its last frame (ping-pong:
//            the turn), or FN_END_FADE frames before its end (one shot: the fade)
//   reverse: while it stays above `lower`: the region's start (loops), or FN_END_FADE frames above it (one shot)
static inline fn_u32 fn_steady_frames(fn_u32 pos, fn_u32 dir, const FuneralRegion* g, int loop, fn_u32 inc_int) {
    fn_u32 sh = 0;
    while ((1u << sh) < inc_int + 1u && sh < 31u) ++sh;
    if (dir == 0) {
        fn_u32 limit = loop == FN_LOOP_OFF ? (g->re > (fn_u32)FN_END_FADE ? g->re - (fn_u32)FN_END_FADE : 0u)
                                           : loop == FN_LOOP_PINGPONG ? g->re - 1u : g->re;
        if (pos + 1u >= limit) return 0;
        return (limit - pos - 1u) >> sh;
    }
    fn_u32 lower = loop == FN_LOOP_OFF ? g->rs + (fn_u32)FN_END_FADE : g->rs;
    if (pos <= lower) return 0;
    return (pos - lower - 1u) >> sh;
}

// Q15 gain for the last FN_END_FADE source frames before `end`, so a one-shot never clicks. `pos` below `end`.
static inline int fn_end_gain(fn_u32 end, fn_u32 pos, fn_u32 frac) {
    fn_u32 left = end - pos;                              // 1 or more
    if (left >= (fn_u32)FN_END_FADE) return FN_UNITY;
    return (int)((left << 9) - (frac >> 23));             // FN_END_FADE x 512 = unity; at least 1
}

// The same for a reverse playhead: the last FN_END_FADE source frames above `first`. `pos` at or above `first`.
static inline int fn_start_gain(fn_u32 first, fn_u32 pos, fn_u32 frac) {
    fn_u32 above = pos - first;
    if (above >= (fn_u32)FN_END_FADE) return FN_UNITY;
    return (int)((above << 9) + (frac >> 23));            // 0 exactly at `first`
}

static inline void fn_advance(fn_u32* pos, fn_u32* frac, fn_u32 inc_int, fn_u32 inc_frac) {
    fn_u32 was = *frac;
    *frac = was + inc_frac;
    *pos += inc_int + (*frac < was ? 1u : 0u);
}

// 32.32 helpers: a >= b, and a - b for a >= b.
static inline fn_u32 fn_ge(fn_u32 ai, fn_u32 af, fn_u32 bi, fn_u32 bf) { return ai > bi || (ai == bi && af >= bf) ? 1u : 0u; }
static inline void fn_sub(fn_u32 ai, fn_u32 af, fn_u32 bi, fn_u32 bf, fn_u32* ri, fn_u32* rf) {
    *rf = af - bf;
    *ri = ai - bi - (af < bf ? 1u : 0u);
}

// The voice's playhead leaves for somewhere else: where it was keeps sounding as a fading tail, if no tail is under way,
// holding at the sample's edge rather than stopping there (a boundary tail). It starts inside the sample: a position
// at or past its end is held at its last frame. Answers 1 when a tail began. `fast` (phase 3.0.3): 1 for a loop's wrap
// at FN_FAST_INC source frames a step or more, which fades over FN_TAIL_FAST frames; 0 for FN_TAIL frames.
static inline fn_u32 fn_tail_from_head(FuneralVoice* v, fn_u32 frames, fn_u32 fast) {
    if (v->tail_left || frames == 0) return 0;
    v->tail_pos = v->pos;
    v->tail_frac = v->frac;
    if (v->tail_pos >= frames) { v->tail_pos = frames - 1u; v->tail_frac = 0; }
    v->tail_dir = v->dir;
    v->tail_left = FN_TAIL;
    v->tail_step = fast ? (fn_u32)FN_TAIL_FAST_STEP : 1u;
    v->tail_gain = v->gain;
    v->tail_hold = 1;
    return 1;
}

// Phase 3.0.3: a loop's wrap begins its crossfade. The length is chosen here, from the block's increment (the
// firmware's step, which carries pitch bend and glide, times TUNE, held to FN_INC_MOST), and kept for the whole fade: a
// pitch that crosses FN_FAST_INC later changes only the fades that begin after it.
static inline fn_u32 fn_tail_at_wrap(FuneralVoice* v, fn_u32 frames, fn_u32 inc_int) {
    fn_u32 fast = inc_int >= (fn_u32)FN_FAST_INC ? 1u : 0u;
    if (!fn_tail_from_head(v, frames, fast)) return 0;
    if (fast) ++v->fast_fades;
    else ++v->fades;
    return 1;
}

// At a block's start: the region may have moved under a sounding playhead (START or LENGTH turned). Put the playhead
// back inside it, as the loop mode would, leaving a tail where it was so the jump does not click:
//   past the region's end      forward one shot: ends; forward loop: to the first frame; otherwise to the last frame,
//                              reverse (a ping-pong turns there)
//   before the region's start  reverse one shot: ends; reverse loop: to the last frame; otherwise to the first frame,
//                              forward (a ping-pong turns there)
static inline void fn_relocate(FuneralVoice* v, const FuneralRegion* g, int loop, fn_u32 frames) {
    fn_u32 e = g->re - 1u;                                // the region's last frame
    if (v->pos >= g->re) {
        fn_tail_from_head(v, frames, 0);                  // a region move: FN_TAIL frames at every pitch
        if (v->dir == 0 && loop == FN_LOOP_OFF) { v->sounding = 0; return; }
        if (v->dir == 0 && loop == FN_LOOP_FORWARD) v->pos = g->rs;
        else { v->pos = e; v->dir = 1; }
        v->frac = 0;
    } else if (v->pos < g->rs) {
        fn_tail_from_head(v, frames, 0);
        if (v->dir == 1 && loop == FN_LOOP_OFF) { v->sounding = 0; return; }
        if (v->dir == 1 && loop == FN_LOOP_FORWARD) v->pos = e;
        else { v->pos = g->rs; v->dir = 0; }
        v->frac = 0;
    }
}

// One output frame's move of the voice's playhead, by the loop mode, at most a fixed number of steps. The playhead is
// inside the region before (rs <= pos < re) and, unless the note ends, after.
static inline void fn_move(FuneralVoice* v, const FuneralRegion* g, int loop, fn_u32 frames, fn_u32 inc_int, fn_u32 inc_frac) {
    fn_u32 e = g->re - 1u;
    if (v->dir == 0) {
        if (loop == FN_LOOP_PINGPONG) {                   // turn at the last frame: the turn frame is played once
            fn_u32 ti = v->pos, tf = v->frac;
            fn_advance(&ti, &tf, inc_int, inc_frac);
            if (ti > e || (ti == e && tf != 0)) {
                fn_u32 oi, of;
                fn_sub(ti, tf, e, 0, &oi, &of);           // how far past the last frame
                if (fn_ge(oi, of, e - g->rs, 0)) { v->pos = g->rs; v->frac = 0; }
                else fn_sub(e, 0, oi, of, &v->pos, &v->frac);
                v->dir = 1;
            } else {
                v->pos = ti;
                v->frac = tf;
            }
            return;
        }
        fn_advance(&v->pos, &v->frac, inc_int, inc_frac);
        if (v->pos < g->re) return;
        if (loop == FN_LOOP_OFF) {                        // the end of a one shot (phase 1.1 stopped here too)
            v->sounding = 0;
            return;
        }
        fn_tail_at_wrap(v, frames, inc_int);              // the loop's wrap: what lies past the end fades out from there
        v->pos -= g->rl;                                  // one region back: inside it unless the step was longer
        if (v->pos >= g->re || v->pos < g->rs) { v->pos = g->rs; v->frac = 0; }
        return;
    }
    // reverse: the distance above the region's first frame, against the step
    fn_u32 di = v->pos - g->rs, df = v->frac;
    if (fn_ge(di, df, inc_int, inc_frac)) {
        fn_u32 was = v->frac;
        v->frac = was - inc_frac;
        v->pos = v->pos - inc_int - (was < inc_frac ? 1u : 0u);
        return;
    }
    fn_u32 ri, rf;
    fn_sub(inc_int, inc_frac, di, df, &ri, &rf);          // how far below the first frame the step would go
    if (loop == FN_LOOP_OFF) {                            // the end of a reverse one shot
        v->sounding = 0;
        return;
    }
    if (loop == FN_LOOP_PINGPONG) {                       // turn at the first frame
        if (fn_ge(ri, rf, e - g->rs, 0)) { v->pos = e; v->frac = 0; }
        else { v->pos = g->rs + ri; v->frac = rf; }
        v->dir = 0;
        return;
    }
    // a reverse loop's wrap: what lies below the region fades out from where the step went (held at frame 0)
    if (fn_tail_at_wrap(v, frames, inc_int)) {
        if (fn_ge(g->rs, 0, ri, rf)) fn_sub(g->rs, 0, ri, rf, &v->tail_pos, &v->tail_frac);
        else { v->tail_pos = 0; v->tail_frac = 0; }
    }
    if (fn_ge(ri, rf, g->rl, 0)) { v->pos = e; v->frac = 0; }
    else fn_sub(g->re, 0, ri, rf, &v->pos, &v->frac);
    if (v->pos >= g->re) { v->pos = e; v->frac = 0; }
}

// One output frame's move of the tail. A boundary tail (tail_hold) holds at the sample's first or last frame; a
// retrigger's tail (phase 1.1's) ends there.
static inline void fn_move_tail(FuneralVoice* v, fn_u32 frames, fn_u32 inc_int, fn_u32 inc_frac) {
    if (v->tail_dir == 0) {
        fn_advance(&v->tail_pos, &v->tail_frac, inc_int, inc_frac);
        if (v->tail_hold && v->tail_pos >= frames) { v->tail_pos = frames - 1u; v->tail_frac = 0; }
        return;
    }
    if (!fn_ge(v->tail_pos, v->tail_frac, inc_int, inc_frac)) {   // the step would go below frame 0
        if (v->tail_hold) { v->tail_pos = 0; v->tail_frac = 0; }
        else v->tail_left = 0;
        return;
    }
    fn_sub(v->tail_pos, v->tail_frac, inc_int, inc_frac, &v->tail_pos, &v->tail_frac);
}

// Renders one block of one voice into `out`: 2 x FN_FRAMES words, left and right in turn, always all of them.
//   p       the block's parameter values (fn_default_params for phase 1.1's playback)
//   step    the block's pitch step (see above)
//   events  FN_BEGINS / FN_ENDS / FN_FRESH since the voice's last block
// Envelope, velocity, pan, glide and the voice mix are the firmware's: none of them is applied here.
//
// When parameters take effect:
//   TUNE and LOOP     every block, on sounding notes (a loop mode change acts at the next boundary the note meets)
//   START and LENGTH  every block, on sounding notes: the region moves under the playhead; a playhead left outside it
//                     is put back inside (fn_relocate), with a tail so the jump does not click
//   LENGTH's sign     at the next note only: a note keeps the direction it began with (ping-pong turns it at the ends)
static inline void fn_render(FuneralVoice* v, const FuneralSource* s, const FuneralParams* p, fn_u32 step, fn_u32 events, int* out) {
    if (events & (fn_u32)FN_FRESH) {                     // handed anew: nothing it held belongs to this note
        v->pos = v->frac = 0;
        v->sounding = 0;
        v->gen = 0;
        v->gain = FN_UNITY;
        v->dir = 0;
        v->tail_pos = v->tail_frac = v->tail_left = v->tail_gain = v->tail_dir = v->tail_hold = 0;
        v->tail_step = 1;
    }
    fn_u32 valid = s->data != 0 && s->frames != 0 ? 1u : 0u;
    FuneralRegion g;
    fn_region(s->frames, p->start, p->length, &g);
    int loop = p->loop < FN_LOOP_OFF ? FN_LOOP_OFF : p->loop > FN_LOOP_PINGPONG ? FN_LOOP_PINGPONG : p->loop;
    if (events & (fn_u32)FN_BEGINS) {
        if (v->sounding && valid && v->gen == s->gen && v->pos < s->frames) {  // retrigger: fade the old playhead
            v->tail_pos = v->pos;
            v->tail_frac = v->frac;
            v->tail_left = FN_TAIL;                       // a retrigger: FN_TAIL frames at every pitch
            v->tail_step = 1;
            v->tail_gain = v->gain;
            v->tail_dir = v->dir;
            v->tail_hold = 0;
        } else {
            v->tail_left = 0;
        }
        v->dir = g.reverse;
        v->pos = g.reverse ? g.re - 1u : g.rs;            // reverse begins at the region's last frame
        v->frac = 0;
        v->gen = s->gen;
        v->sounding = valid;
        if (!s->quiet) v->gain = FN_UNITY;                // a new note starts at full level unless a drop is near
    }
    if (!valid || v->gen != s->gen) {                    // no sample, or a different one than the note began on
        v->sounding = 0;
        v->tail_left = 0;
    }
    if (v->tail_left && v->tail_pos >= s->frames) v->tail_left = 0;   // never read past the sample
    if (v->sounding) fn_relocate(v, &g, loop, s->frames);
    if (!v->sounding && !v->tail_left) {
        for (fn_u32 k = 0; k < 2u * (fn_u32)FN_FRAMES; ++k) out[k] = 0;
        return;
    }
    fn_u32 inc_int, inc_frac;
    fn_increment_tuned(step, p->tune, &inc_int, &inc_frac);
    fn_u32 target = s->quiet ? 0u : (fn_u32)FN_UNITY;
    fn_u32 level = p->level > (fn_u32)FN_UNITY ? (fn_u32)FN_UNITY : p->level;
    // Every gain below is Q15 at most FN_UNITY and every sample value at most 32768 in size, so each product of two
    // fits in 32 bits; the sum of the note and its tail is clamped to 16 bits.
    FnFrames kept;                                         // phase 3.0.1: the frames last read, for this block only
    fn_frames_begin(&kept, s);
    fn_u32 k = 0;
    while (k < (fn_u32)FN_FRAMES) {
        // Phase 3.0.1, the steady stretch: while the note plays with no tail, no drop fade moving and, for as many
        // frames as fn_steady_frames can promise, no boundary, turn or one-shot fade, each frame is what the general
        // frame below computes in that case (a read, the constant gain, a move), without its per-frame checks. The
        // gain (gain x level) cannot change in the stretch, the tail's gain clamp is the same at every frame of it,
        // and unity gain (the usual LEVEL 100) is exact without its multiply: (l x 32768) >> 15 = l.
        if (v->sounding && !v->tail_left && v->gain == target) {
            fn_u32 n = fn_steady_frames(v->pos, v->dir, &g, loop, inc_int);
            if (n > (fn_u32)FN_FRAMES - k) n = (fn_u32)FN_FRAMES - k;
            if (n) {
                if (v->tail_gain > v->gain) v->tail_gain = v->gain;
                int gn = (int)((v->gain * level) >> 15);
                fn_u32 pos = v->pos, frac = v->frac;
                int* o = out + 2u * k;
                k += n;
                if (v->dir == 0) {
                    for (; n; --n, o += 2) {
                        int l, r;
                        fn_read_kept(s, &kept, pos, frac, &l, &r);
                        if (gn != FN_UNITY) { l = (l * gn) >> 15; r = (r * gn) >> 15; }
                        o[0] = (int)((fn_u32)fn_clamp16(l) << 16);
                        o[1] = (int)((fn_u32)fn_clamp16(r) << 16);
                        fn_u32 was = frac;
                        frac = was + inc_frac;
                        pos += inc_int + (frac < was ? 1u : 0u);
                    }
                } else {
                    for (; n; --n, o += 2) {
                        int l, r;
                        fn_read_kept(s, &kept, pos, frac, &l, &r);
                        if (gn != FN_UNITY) { l = (l * gn) >> 15; r = (r * gn) >> 15; }
                        o[0] = (int)((fn_u32)fn_clamp16(l) << 16);
                        o[1] = (int)((fn_u32)fn_clamp16(r) << 16);
                        fn_u32 was = frac;
                        frac = was - inc_frac;
                        pos = pos - inc_int - (was < inc_frac ? 1u : 0u);
                    }
                }
                v->pos = pos;
                v->frac = frac;
                continue;
            }
        }
        // Phase 3.0.1, the crossfade stretch: a tail fading (after a retrigger, a loop's wrap or a region move), the
        // drop fade not moving, and for n frames neither the playhead nor the tail near a boundary, a turn, a one-shot
        // fade or the sample's edges (the tail kept FN_END_FADE frames inside the sample, so neither its edge fade nor
        // its hold applies). n stays below tail_left, so the tail is still there after every frame of the stretch and
        // the playhead's fade-in uses the same tail_left as the general frame does. Each frame is the general frame's
        // arithmetic in that case, in the same order. Phase 3.0.3: FN_TAIL fades only (tail_step 1), so this loop is
        // phase 3.0.1's; a short crossfade's 32 frames take the general frame.
        if (v->sounding && v->tail_left > 1u && v->tail_step == 1u && v->gain == target) {
            FuneralRegion whole;
            whole.rs = 0;
            whole.re = s->frames;
            whole.rl = s->frames;
            whole.reverse = 0;
            fn_u32 n = fn_steady_frames(v->pos, v->dir, &g, loop, inc_int);
            fn_u32 nt = fn_steady_frames(v->tail_pos, v->tail_dir, &whole, FN_LOOP_OFF, inc_int);
            if (nt < n) n = nt;
            if (n > v->tail_left - 1u) n = v->tail_left - 1u;
            if (n > (fn_u32)FN_FRAMES - k) n = (fn_u32)FN_FRAMES - k;
            if (n) {
                if (v->tail_gain > v->gain) v->tail_gain = v->gain;
                fn_u32 tgain = v->tail_gain, hold = v->tail_hold, tleft = v->tail_left;
                int g0 = level == (fn_u32)FN_UNITY ? (int)v->gain : (int)((v->gain * level) >> 15);
                fn_u32 pos = v->pos, frac = v->frac, tpos = v->tail_pos, tfrac = v->tail_frac;
                fn_u32 fwd = v->dir == 0 ? 1u : 0u, tfwd = v->tail_dir == 0 ? 1u : 0u;
                int* o = out + 2u * k;
                k += n;
                for (; n; --n, o += 2) {
                    int l, r, tl, tr;
                    fn_read(s, tpos, tfrac, &tl, &tr);
                    int gt = tgain == (fn_u32)FN_UNITY ? (int)(tleft << 8) : (int)(((tleft << 8) * tgain) >> 15);
                    if (level != (fn_u32)FN_UNITY) gt = (int)(((fn_u32)gt * level) >> 15);
                    int left = (tl * gt) >> 15, right = (tr * gt) >> 15;
                    fn_u32 was = tfrac;
                    if (tfwd) { tfrac = was + inc_frac; tpos += inc_int + (tfrac < was ? 1u : 0u); }
                    else { tfrac = was - inc_frac; tpos = tpos - inc_int - (was < inc_frac ? 1u : 0u); }
                    --tleft;
                    fn_read_kept(s, &kept, pos, frac, &l, &r);
                    int gn = hold ? (g0 * (int)(((fn_u32)FN_TAIL - tleft) << 8)) >> 15 : g0;
                    left += (l * gn) >> 15;
                    right += (r * gn) >> 15;
                    o[0] = (int)((fn_u32)fn_clamp16(left) << 16);
                    o[1] = (int)((fn_u32)fn_clamp16(right) << 16);
                    was = frac;
                    if (fwd) { frac = was + inc_frac; pos += inc_int + (frac < was ? 1u : 0u); }
                    else { frac = was - inc_frac; pos = pos - inc_int - (was < inc_frac ? 1u : 0u); }
                }
                v->pos = pos;
                v->frac = frac;
                v->tail_pos = tpos;
                v->tail_frac = tfrac;
                v->tail_left = tleft;
                continue;
            }
        }
        // The general frame: phase 2.2's, unchanged but for a short crossfade's count down (phase 3.0.3).
        if (v->gain < target) v->gain = v->gain + (fn_u32)FN_RAMP > target ? target : v->gain + (fn_u32)FN_RAMP;
        else if (v->gain > target) v->gain = v->gain < target + (fn_u32)FN_RAMP ? target : v->gain - (fn_u32)FN_RAMP;
        if (v->tail_gain > v->gain) v->tail_gain = v->gain;   // a drop fade also fades the tail
        int left = 0, right = 0;
        // The tail first: a tail that the playhead's move below begins is first heard at the next frame, so the
        // frame of a loop's wrap is not heard twice.
        if (v->tail_left) {                                // tail_pos < frames here
            int l, r;
            fn_read(s, v->tail_pos, v->tail_frac, &l, &r);
            // Phase 3.0.1: a factor of exactly FN_UNITY skips its multiply ((x x 32768) >> 15 = x for these sizes).
            int gn = v->tail_gain == (fn_u32)FN_UNITY ? (int)(v->tail_left << 8)
                                                      : (int)(((v->tail_left << 8) * v->tail_gain) >> 15);   // FN_TAIL x 256 = unity, falling
            if (level != (fn_u32)FN_UNITY) gn = (int)(((fn_u32)gn * level) >> 15);
            if (!v->tail_hold) {                           // a retrigger's tail fades out at the sample's edge
                int e = v->tail_dir == 0 ? fn_end_gain(s->frames, v->tail_pos, v->tail_frac) : fn_start_gain(0, v->tail_pos, v->tail_frac);
                if (e != FN_UNITY) gn = (gn * e) >> 15;
            }
            left += (l * gn) >> 15;
            right += (r * gn) >> 15;
            fn_move_tail(v, s->frames, inc_int, inc_frac);
            if (v->tail_left) {
                --v->tail_left;
                // Phase 3.0.3: a short crossfade counts down FN_TAIL_FAST_STEP a frame (tail_left stays a multiple of it).
                // Written as phase 3.0.1's count down and a rare second step: that keeps the steady loops' registers as
                // phase 3.0.1's compiler placed them (one subtraction by tail_step spilled them).
                if (v->tail_step != 1u) v->tail_left -= (fn_u32)FN_TAIL_FAST_STEP - 1u;
            }
            if (v->tail_left && v->tail_pos >= s->frames) v->tail_left = 0;
        }
        if (v->sounding) {                                 // rs <= pos < re <= frames here
            int l, r;
            fn_read(s, v->pos, v->frac, &l, &r);
            int gn = level == (fn_u32)FN_UNITY ? (int)v->gain : (int)((v->gain * level) >> 15);
            if (loop == FN_LOOP_OFF) {                     // a one shot fades over the end of its region
                int e = v->dir == 0 ? fn_end_gain(g.re, v->pos, v->frac) : fn_start_gain(g.rs, v->pos, v->frac);
                if (e != FN_UNITY) gn = (gn * e) >> 15;
            }
            if (v->tail_left && v->tail_hold)              // a boundary tail: the playhead fades in as the tail fades out
                gn = (gn * (int)(((fn_u32)FN_TAIL - v->tail_left) << 8)) >> 15;
            left += (l * gn) >> 15;
            right += (r * gn) >> 15;
            fn_move(v, &g, loop, s->frames, inc_int, inc_frac);
        }
        out[2u * k] = (int)((fn_u32)fn_clamp16(left) << 16);
        out[2u * k + 1u] = (int)((fn_u32)fn_clamp16(right) << 16);
        ++k;
    }
}

// ---------------------------------------------------------------- phase 2.2: the playhead, published once a block
//
// After each voice's render, funeral.cpp publishes where that voice's playhead is, as ONE aligned word, so the display
// thread never reads half of an update: valid (bit 31), reverse (bit 30), the synth slot (bits 27-29), the low 7 bits
// of the sample's generation (bits 20-26) and the source frame (bits 0-19; the largest sample, 529,200 frames, needs
// 20). A voice that is not sounding (no note yet, a one shot finished, the sample replaced or gone) publishes 0. The
// position is the playhead render itself keeps and moves: nothing is estimated from time.

enum { FN_CURSOR_POS_BITS = 20 };
static const fn_u32 FN_CURSOR_VALID = 0x80000000u;
static const fn_u32 FN_CURSOR_POS_MASK = (1u << FN_CURSOR_POS_BITS) - 1u;

static inline fn_u32 fn_cursor_word(const FuneralVoice* v, fn_u32 slot) {
    if (!v->sounding || v->pos > FN_CURSOR_POS_MASK) return 0;
    return FN_CURSOR_VALID | ((v->dir & 1u) << 30) | ((slot & 7u) << 27) | ((v->gen & 0x7fu) << FN_CURSOR_POS_BITS) | v->pos;
}

// The word's position, when it is valid, for `slot`, for the sample of generation `gen`, and inside `frames`.
static inline fn_u32 fn_cursor_at(fn_u32 word, fn_u32 slot, fn_u32 gen, fn_u32 frames, fn_u32* pos) {
    if (!(word & FN_CURSOR_VALID)) return 0;
    if (((word >> 27) & 7u) != (slot & 7u)) return 0;
    if (((word >> FN_CURSOR_POS_BITS) & 0x7fu) != (gen & 0x7fu)) return 0;
    fn_u32 p = word & FN_CURSOR_POS_MASK;
    if (p >= frames) return 0;
    *pos = p;
    return 1;
}

// Which voice's playhead to show: of the voices rendered since the display's previous frame (`count` moved: the
// firmware still renders them, in their release too), whose word is valid for the slot and sample, the one whose note
// began last (`serial`, counted by render at each OP1F_VOICE_BEGINS; compared so that the count may wrap). Answers the
// voice, or `voices` for none. `last` holds each voice's count as seen at the previous frame and is updated.
static inline fn_u32 fn_pick_cursor(const fn_u32* word, const fn_u32* serial, const fn_u32* count, fn_u32* last, fn_u32 voices,
                                    fn_u32 slot, fn_u32 gen, fn_u32 frames, fn_u32* pos) {
    fn_u32 best = voices, best_serial = 0;
    for (fn_u32 i = 0; i < voices; ++i) {
        fn_u32 c = count[i];
        fn_u32 alive = c != last[i] ? 1u : 0u;
        last[i] = c;
        fn_u32 p;
        if (!alive || !fn_cursor_at(word[i], slot, gen, frames, &p)) continue;
        if (best == voices || (int)(serial[i] - best_serial) > 0) {
            best = i;
            best_serial = serial[i];
            *pos = p;
        }
    }
    return best;
}

// ---------------------------------------------------------------- phase 2.2: the zoom's viewport (display only)
//
// ZOOM 0 to 4 shows 1/1, 1/2, 1/4, 1/8 or 1/16 of the sample: `span` = frames >> zoom, but never fewer than
// FN_REGION_LEAST frames (or the whole sample when it is shorter). The view is placed so that START sits near its middle,
// on a grid of a power of two no larger than span / 8, so small moves of START do not move the view (and do not cost a
// new overview); it is held inside the sample. Nothing here changes what is heard.
enum { FN_ZOOM_MOST = 4 };

static inline void fn_viewport(fn_u32 frames, fn_u32 start_frame, fn_u32 zoom, fn_u32* vstart, fn_u32* vspan) {
    *vstart = 0;
    *vspan = frames;
    if (frames == 0) return;
    if (zoom > (fn_u32)FN_ZOOM_MOST) zoom = FN_ZOOM_MOST;
    fn_u32 least = frames < (fn_u32)FN_REGION_LEAST ? frames : (fn_u32)FN_REGION_LEAST;
    fn_u32 span = frames >> zoom;
    if (span < least) span = least;
    fn_u32 grid = 1;                                       // the largest power of two <= span / 8 (at least 1)
    while ((grid << 1) <= (span >> 3)) grid <<= 1;
    fn_u32 half = span >> 1;
    fn_u32 v = start_frame > half ? start_frame - half : 0u;
    v &= ~(grid - 1u);
    if (v > frames - span) v = frames - span;
    *vstart = v;
    *vspan = span;
}

// A frame's pixel in a view `width` pixels wide: 0 to width, or -1 when the frame lies outside [vstart, vstart + vspan].
// `per_frame` is width x 2^16 / vspan, worked out once per view (the display thread's own division).
static inline int fn_view_x(fn_u32 frame, fn_u32 vstart, fn_u32 vspan, fn_u32 per_frame, fn_u32 width) {
    if (frame < vstart || frame - vstart > vspan) return -1;
    fn_u32 x = ((frame - vstart) * per_frame) >> 16;       // (frame - vstart) <= vspan: at most width x 2^16 before
    return x > width ? (int)width : (int)x;
}

#endif
