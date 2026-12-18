// FUNERAL phase 5.1: factory samples (a proof of concept). The page's loader of the factory library and the rule of
// which sample a slot plays. Display thread only: render never includes this header and never calls into it.
//
// The library lies in the pack's own folder (user/pf/funeral/, `funeral` in the disk mode) as chunk files, sNN_CC.fnr
// (NN the sample's id, CC the chunk's number): a 64-byte header and at most 32,768 bytes of 16-bit PCM each, the format
// of examples/funeral/tools/factory_library.py, which writes them. The loader reads at most one chunk a frame (the
// base's op1f_read, whole files only, from the frame function only) into a staging area, checks its header and sums
// there, and only then copies it into the sample's place in the bank.
//
// Memory: one working-memory ask (the recipe's `factory`), held for the whole run. Its first FF_STAGING bytes are the
// staging area; the rest is the bank. A sample's place in the bank is taken once, at its first chunk, and never given
// back or moved: a published pointer stays valid until the unit stops, and no slot can be left pointing at memory that
// is reused. Several slots that name the same sample share its one copy (the bank is read-only once a sample is ready).
//
// A sample becomes playable (FF_READY) only once every chunk has landed and been checked; before that the loader
// publishes nothing of it. Loading is demand-driven: only samples a riding slot names are read, one at a time, in
// slot order. A load another slot no longer wants pauses where it stands and continues when wanted again.
//
// While the disk mode is open nothing is read (the computer owns the folder). When it closes, a sample that was not
// yet complete starts again from its first chunk (its place kept, if the files still have its size), and a sample
// that was missing or damaged is tried again; a complete sample is never read again during the run.
//
// Freestanding: no library, no division, no allocation; the host tests (tests/funeral_factory_test.cpp) compile it
// with the computer's compiler.

#ifndef FUNERAL_FACTORY_H
#define FUNERAL_FACTORY_H

#include "funeral_play.h"                               // FuneralSeen, fn_wanted (the user's cut, as published since phase 1)

typedef unsigned int ff_u32;
typedef unsigned short ff_u16;
typedef unsigned char ff_u8;

enum {
    FF_IDS_MOST = 63,                   // sample ids 1 to 63; 0 is "no factory sample"
    FF_CHUNKS_MOST = 64,
    FF_HEADER = 64,
    FF_PAYLOAD_MOST = 32768,
    FF_STAGING = FF_HEADER + FF_PAYLOAD_MOST,           // 32,832 bytes
    FF_STAGING_ROOM = 32896,                            // the staging area rounded up to 128 bytes: the bank starts behind it
    FF_RATE = 44100,
    FF_ROOM_MONO = 529200,              // a synth sound's room, as a user's cut: the render's assumptions hold unchanged
    FF_ROOM_STEREO = 264600,
    FF_NAME = 16,
    FF_VERSION = 1,
    FF_TRIES = 3,                       // a read that fails (not a missing or damaged file) is tried this often
    FF_HOLD_MS = 7000                   // after the start, a factory sample waits this long before it is published (below)
};

static const ff_u32 FF_MAGIC = 0x4C524E46u;             // the bytes 'F', 'N', 'R', 'L' read as a little-endian word
static const ff_u32 FF_SUM_SEED = 0x464E524Cu, FF_SUM_STEP = 0x9E3779B9u;

// A sample's state.
enum { FF_NONE = 0, FF_LOADING = 1, FF_READY = 2, FF_MISSING = 3, FF_BAD = 4, FF_NO_ROOM = 5 };

// Why a sample is FF_BAD or a chunk was refused (the log says it).
enum {
    FF_WHY_NONE = 0, FF_WHY_SHORT, FF_WHY_MAGIC, FF_WHY_VERSION, FF_WHY_HEADER_SUM, FF_WHY_ID, FF_WHY_CHUNK, FF_WHY_FORMAT,
    FF_WHY_SIZE, FF_WHY_PAYLOAD_SUM, FF_WHY_NAME, FF_WHY_CHANGED, FF_WHY_TOO_LARGE, FF_WHY_CHUNK_MISSING, FF_WHY_READ
};

// What one step did, for the frame function's log line.
enum { FF_DID_NOTHING = 0, FF_DID_CHUNK, FF_DID_READY, FF_DID_MISSING, FF_DID_BAD, FF_DID_NO_ROOM, FF_DID_RETRY };

struct FfEntry {
    ff_u32 state;
    short* region;                      // its place in the bank, 0 until its first chunk was taken; never moved
    ff_u32 region_bytes;
    ff_u32 frames, stereo, chunks, chunk_frames;
    ff_u32 next;                        // the next chunk to read
    ff_u32 tries;                       // failed reads of the chunk `next`
    ff_u32 why;                         // FF_WHY_* when FF_BAD
    ff_u32 began_ms, ready_ms;          // for the log
    char name[FF_NAME];
};

struct FfLibrary {
    ff_u8* staging;                     // 0 until the working memory is there
    ff_u8* bank;
    ff_u32 bank_bytes, used;
    ff_u32 current;                     // the id being loaded, 0 for none
    FfEntry e[FF_IDS_MOST + 1];         // by id; e[0] unused
};

struct FfEvent {
    ff_u32 did, id, chunk, why;
    int answer;                         // the read's answer
};

// The base's read, as the page hands it in: the bytes read, or less than 0 (FF_NO_FILE as op1f_read's OP1F_NO_FILE,
// FF_TOO_LARGE as OP1F_TOO_LARGE, any other < 0 a failure).
enum { FF_NO_FILE = -1, FF_TOO_LARGE = -2 };
typedef int (*FfRead)(void* context, const char* name, void* buffer, ff_u32 room);

// ---------------------------------------------------------------- small parts

static inline ff_u32 ff_sum(const ff_u8* p, ff_u32 n) {
    ff_u32 h = FF_SUM_SEED, i = 0;
    for (; i + 1u < n; i += 2u) {
        ff_u32 w = (ff_u32)p[i] | ((ff_u32)p[i + 1u] << 8);
        h = ((h << 5) | (h >> 27)) ^ w;
        h += FF_SUM_STEP;
    }
    if (i < n) {
        h = ((h << 5) | (h >> 27)) ^ (ff_u32)p[i];
        h += FF_SUM_STEP;
    }
    return h;
}

static inline ff_u32 ff_u16_at(const ff_u8* p, ff_u32 at) { return (ff_u32)p[at] | ((ff_u32)p[at + 1u] << 8); }
static inline ff_u32 ff_u32_at(const ff_u8* p, ff_u32 at) {
    return (ff_u32)p[at] | ((ff_u32)p[at + 1u] << 8) | ((ff_u32)p[at + 2u] << 16) | ((ff_u32)p[at + 3u] << 24);
}

// Two decimal digits of n (0 to 99) by subtraction.
static inline void ff_two_digits(char* out, ff_u32 n) {
    ff_u32 tens = 0;
    while (n >= 10u) { n -= 10u; ++tens; }
    out[0] = (char)('0' + (tens > 9u ? 9u : tens));
    out[1] = (char)('0' + n);
}

// "sNN_CC.fnr" and its end: 11 bytes.
static inline void ff_chunk_name(char* out, ff_u32 id, ff_u32 chunk) {
    out[0] = 's';
    ff_two_digits(out + 1, id);
    out[3] = '_';
    ff_two_digits(out + 4, chunk);
    out[6] = '.'; out[7] = 'f'; out[8] = 'n'; out[9] = 'r'; out[10] = 0;
}

static inline ff_u32 ff_id_valid(int value) { return value >= 1 && value <= (int)FF_IDS_MOST ? 1u : 0u; }

// ---------------------------------------------------------------- the library

// Zero state: no memory yet. Call once; ff_attach when op1f_memory answers.
static inline void ff_clear(FfLibrary* lib) {
    ff_u8* p = (ff_u8*)lib;
    for (ff_u32 i = 0; i < (ff_u32)sizeof(FfLibrary); ++i) p[i] = 0;
}

// The working memory, once: `memory` 32-aligned, `bytes` its size. Answers 1 when it is taken.
static inline ff_u32 ff_attach(FfLibrary* lib, void* memory, ff_u32 bytes) {
    if (lib->staging != 0 || memory == 0 || bytes <= (ff_u32)FF_STAGING_ROOM) return 0;
    lib->staging = (ff_u8*)memory;
    lib->bank = lib->staging + FF_STAGING_ROOM;
    lib->bank_bytes = bytes - (ff_u32)FF_STAGING_ROOM;
    lib->used = 0;
    return 1;
}

static inline const FfEntry* ff_entry(const FfLibrary* lib, int id) { return ff_id_valid(id) ? &lib->e[id] : 0; }

// The disk mode closed: the computer may have brought, changed or taken files. A sample not yet complete starts again
// from its first chunk; a missing or damaged one is tried again. A complete one stays as it is.
static inline void ff_disk_closed(FfLibrary* lib) {
    for (ff_u32 id = 1; id <= (ff_u32)FF_IDS_MOST; ++id) {
        FfEntry* e = &lib->e[id];
        if (e->state == (ff_u32)FF_READY) continue;
        if (e->state == (ff_u32)FF_LOADING || e->state == (ff_u32)FF_MISSING || e->state == (ff_u32)FF_BAD) {
            e->state = FF_NONE;
            e->next = 0;
            e->tries = 0;
            e->why = FF_WHY_NONE;
        }
    }
    lib->current = 0;
}

// The checks of a chunk's header and payload in the staging area, `got` bytes read, for chunk `k` of sample `id`.
// Answers FF_WHY_NONE when the chunk is good, with its frames in *frames, and the sample's shape in the out words
// (from chunk 0; later chunks must agree with `e`).
static inline ff_u32 ff_check(const ff_u8* s, ff_u32 got, ff_u32 id, ff_u32 k, const FfEntry* e,
                              ff_u32* channels, ff_u32* total, ff_u32* chunk_frames, ff_u32* chunks, ff_u32* frames) {
    if (got < (ff_u32)FF_HEADER) return FF_WHY_SHORT;
    if (ff_u32_at(s, 0) != FF_MAGIC) return FF_WHY_MAGIC;
    if (ff_u16_at(s, 4) != (ff_u32)FF_VERSION || ff_u16_at(s, 6) != (ff_u32)FF_HEADER) return FF_WHY_VERSION;
    if (ff_u32_at(s, 56) != ff_sum(s, 56) || ff_u32_at(s, 60) != 0u) return FF_WHY_HEADER_SUM;
    if (ff_u16_at(s, 8) != id) return FF_WHY_ID;
    if (ff_u16_at(s, 10) != k) return FF_WHY_CHUNK;
    ff_u32 n = ff_u16_at(s, 12), ch = ff_u16_at(s, 14), rate = ff_u32_at(s, 16), all = ff_u32_at(s, 20);
    ff_u32 first = ff_u32_at(s, 24), cf = ff_u32_at(s, 28), payload = ff_u32_at(s, 32);
    if (ch != 1u && ch != 2u) return FF_WHY_FORMAT;
    if (rate != (ff_u32)FF_RATE) return FF_WHY_FORMAT;
    if (all == 0u || all > (ch == 2u ? (ff_u32)FF_ROOM_STEREO : (ff_u32)FF_ROOM_MONO)) return FF_WHY_FORMAT;
    if (cf == 0u || cf > (ff_u32)FF_PAYLOAD_MOST || cf * ch * 2u > (ff_u32)FF_PAYLOAD_MOST) return FF_WHY_FORMAT;
    if (n == 0u || n > (ff_u32)FF_CHUNKS_MOST || (n - 1u) * cf >= all || n * cf < all) return FF_WHY_FORMAT;
    if (k >= n) return FF_WHY_CHUNK;
    if (first != k * cf) return FF_WHY_FORMAT;
    ff_u32 these = k + 1u < n ? cf : all - first;
    if (payload != these * ch * 2u || got != (ff_u32)FF_HEADER + payload) return FF_WHY_SIZE;
    const ff_u8* name = s + 40;
    ff_u32 ended = 0;
    for (ff_u32 i = 0; i < (ff_u32)FF_NAME; ++i) {
        if (name[i] == 0) { ended = 1; continue; }
        if (ended || name[i] < 0x20u || name[i] > 0x7eu) return FF_WHY_NAME;
    }
    if (!ended || name[0] == 0) return FF_WHY_NAME;
    if (ff_u32_at(s, 36) != ff_sum(s + FF_HEADER, payload)) return FF_WHY_PAYLOAD_SUM;
    if (k > 0u) {
        if (ch != (e->stereo ? 2u : 1u) || all != e->frames || cf != e->chunk_frames || n != e->chunks) return FF_WHY_CHANGED;
        for (ff_u32 i = 0; i < (ff_u32)FF_NAME; ++i)
            if ((char)name[i] != e->name[i]) return FF_WHY_CHANGED;
    }
    *channels = ch;
    *total = all;
    *chunk_frames = cf;
    *chunks = n;
    *frames = these;
    return FF_WHY_NONE;
}

static inline void ff_fail(FfLibrary* lib, FfEntry* e, ff_u32 state, ff_u32 why) {
    e->state = state;
    e->why = why;
    e->tries = 0;
    lib->current = 0;
}

// The sample to load now: the one under way if a slot still names it, else the first named in slot order that is not
// ready, missing, damaged or out of room. `wanted` holds each slot's wanted id (0: none).
static inline ff_u32 ff_pick(const FfLibrary* lib, const ff_u32* wanted, ff_u32 slots) {
    ff_u32 cur = lib->current;
    if (cur != 0u) {
        for (ff_u32 i = 0; i < slots; ++i)
            if (wanted[i] == cur && lib->e[cur].state == (ff_u32)FF_LOADING) return cur;
    }
    for (ff_u32 i = 0; i < slots; ++i) {
        ff_u32 id = wanted[i];
        if (id == 0u || id > (ff_u32)FF_IDS_MOST) continue;
        ff_u32 st = lib->e[id].state;
        if (st == (ff_u32)FF_NONE || st == (ff_u32)FF_LOADING) return id;
    }
    return 0;
}

// One step, once a frame: at most one read. `disk` not 0 while the disk mode is open (nothing is read). `ms` for the
// log's timings. Answers what it did in *ev.
static inline void ff_step(FfLibrary* lib, const ff_u32* wanted, ff_u32 slots, ff_u32 disk, ff_u32 ms, FfRead read, void* context, FfEvent* ev) {
    ev->did = FF_DID_NOTHING;
    ev->id = ev->chunk = ev->why = 0;
    ev->answer = 0;
    if (lib->staging == 0 || disk) return;
    ff_u32 id = ff_pick(lib, wanted, slots);
    if (id == 0u) return;
    FfEntry* e = &lib->e[id];
    if (e->state == (ff_u32)FF_NONE) {
        e->state = FF_LOADING;
        e->next = 0;
        e->tries = 0;
        e->began_ms = ms;
    }
    lib->current = id;
    ff_u32 k = e->next;
    char name[12];
    ff_chunk_name(name, id, k);
    int got = read(context, name, lib->staging, (ff_u32)FF_STAGING);
    ev->id = id;
    ev->chunk = k;
    ev->answer = got;
    if (got == (int)FF_NO_FILE) {
        if (k == 0u) {
            ff_fail(lib, e, FF_MISSING, FF_WHY_NONE);
            ev->did = FF_DID_MISSING;
        } else {
            ff_fail(lib, e, FF_BAD, FF_WHY_CHUNK_MISSING);
            ev->did = FF_DID_BAD;
            ev->why = FF_WHY_CHUNK_MISSING;
        }
        return;
    }
    if (got == (int)FF_TOO_LARGE) {
        ff_fail(lib, e, FF_BAD, FF_WHY_TOO_LARGE);
        ev->did = FF_DID_BAD;
        ev->why = FF_WHY_TOO_LARGE;
        return;
    }
    if (got < 0) {
        if (++e->tries >= (ff_u32)FF_TRIES) {
            ff_fail(lib, e, FF_BAD, FF_WHY_READ);
            ev->did = FF_DID_BAD;
            ev->why = FF_WHY_READ;
        } else {
            ev->did = FF_DID_RETRY;
        }
        return;
    }
    ff_u32 ch = 0, all = 0, cf = 0, n = 0, frames = 0;
    ff_u32 why = ff_check(lib->staging, (ff_u32)got, id, k, e, &ch, &all, &cf, &n, &frames);
    if (why == (ff_u32)FF_WHY_NONE && k == 0u) {
        ff_u32 bytes = ((all * ch * 2u) + 31u) & ~31u;  // whole 32-byte lines: the next sample starts aligned
        if (e->region != 0) {                           // taken before (the disk mode closed during its load)
            if (bytes != e->region_bytes) why = FF_WHY_CHANGED;
        } else if (bytes > lib->bank_bytes - lib->used) {
            ff_fail(lib, e, FF_NO_ROOM, FF_WHY_NONE);
            ev->did = FF_DID_NO_ROOM;
            return;
        } else {
            e->region = (short*)(lib->bank + lib->used);
            e->region_bytes = bytes;
            lib->used += bytes;
        }
        if (why == (ff_u32)FF_WHY_NONE) {
            e->frames = all;
            e->stereo = ch == 2u ? 1u : 0u;
            e->chunk_frames = cf;
            e->chunks = n;
            for (ff_u32 i = 0; i < (ff_u32)FF_NAME; ++i) e->name[i] = (char)lib->staging[40u + i];
        }
    }
    if (why != (ff_u32)FF_WHY_NONE) {
        ff_fail(lib, e, FF_BAD, why);
        ev->did = FF_DID_BAD;
        ev->why = why;
        return;
    }
    // The payload into its place: first frame k x chunk frames, in halfwords. Every place is inside the region: the
    // header's checks hold first + frames <= all, and the region holds all x channels halfwords.
    const ff_u8* from = lib->staging + FF_HEADER;
    ff_u8* to = (ff_u8*)(e->region + k * cf * ch);
    ff_u32 bytes = frames * ch * 2u;
    if ((((unsigned long)to | (unsigned long)from) & 3u) == 0u) {
        const ff_u32* f = (const ff_u32*)from;
        ff_u32* t = (ff_u32*)to;
        ff_u32 words = bytes >> 2;
        for (ff_u32 i = 0; i < words; ++i) t[i] = f[i];
        for (ff_u32 i = words << 2; i < bytes; ++i) to[i] = from[i];
    } else {
        for (ff_u32 i = 0; i < bytes; ++i) to[i] = from[i];
    }
    e->next = k + 1u;
    e->tries = 0;
    if (e->next == e->chunks) {
        e->state = FF_READY;
        e->ready_ms = ms;
        lib->current = 0;
        ev->did = FF_DID_READY;
    } else {
        ev->did = FF_DID_CHUNK;
    }
}

// ---------------------------------------------------------------- what a slot plays

// The source a slot plays.
enum { FF_SOURCE_NONE = 0, FF_SOURCE_USER = 1, FF_SOURCE_FACTORY = 2 };

struct FfChoice {
    const short* data;
    ff_u32 frames, stereo, source, id;
};

// What a slot should publish, in this order:
//   1. the owner's cut: whatever fn_wanted publishes (a drop, or a kept cut the base put back) always comes first
//   2. nothing while the slot is not ours, or while a drop into it is queued or running (fn_wanted's own rule: the
//      voices fade, and a refused drop brings the factory sample back)
//   3. nothing during the first FF_HOLD_MS after the start, while the base may still be putting a kept cut back (its
//      window is 4 s, then 64 KB a frame); the loader already reads during the wait
//   4. the factory sample the slot's `sample` value names, once it is FF_READY: never a part of one
//   5. nothing
// `id` is the slot's sample value this frame (0, or not 1 to 63: no factory sample).
static inline void ff_choose(const FuneralSeen* g, ff_u32 own_ticket, int id, const FfLibrary* lib, ff_u32 ms, FfChoice* out) {
    const short* data;
    ff_u32 frames, stereo;
    fn_wanted(g, own_ticket, &data, &frames, &stereo);
    out->data = data;
    out->frames = frames;
    out->stereo = stereo;
    out->source = frames ? (ff_u32)FF_SOURCE_USER : (ff_u32)FF_SOURCE_NONE;
    out->id = 0;
    if (frames) return;
    if (!g->ok || g->ticket != 0 || own_ticket) return;
    if (ms < (ff_u32)FF_HOLD_MS) return;
    const FfEntry* e = ff_entry(lib, id);
    if (e == 0 || e->state != (ff_u32)FF_READY || e->region == 0 || e->frames == 0) return;
    out->data = e->region;
    out->frames = e->frames;
    out->stereo = e->stereo;
    out->source = FF_SOURCE_FACTORY;
    out->id = (ff_u32)id;
}

// The id a slot's loader should fetch: its sample value while it rides FUNERAL and no cut of the owner's is in it
// (a dropped or kept cut wins, so its factory sample is not needed). 0 for none.
static inline ff_u32 ff_wanted_id(const FuneralSeen* g, ff_u32 own_ticket, int id) {
    if (!g->ok || !ff_id_valid(id)) return 0;
    const short* data;
    ff_u32 frames, stereo;
    fn_wanted(g, own_ticket, &data, &frames, &stereo);
    return frames ? 0u : (ff_u32)id;
}

#endif
