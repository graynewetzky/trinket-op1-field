// TRINKET: one category's banks in memory at a time (REEL's reel_load.h, for one slot). The frame thread only
// (trinket.cpp; the computer's tests drive it the same way). It includes nothing of the base: the reading and the time
// come in as arguments.
//
// The memory ask is one slot, TK_SLOT_BYTES: FUNERAL's loader's staging area (FF_STAGING_ROOM), then the category's
// banks (each one of the loader's samples, ids first_id onwards, chunk files sNN_CC.fnr in the pack's folder). Nothing
// is ever freed, moved or taken beyond it. A category wanted that is not the one in memory replaces it:
//
//   1. quiet:    the audio's bank words are set to 0, the category to -1 and the generation counts on; a voice playing
//                from the old banks plays one falling block and stops that head (trinket_core.h), and new notes are
//                silent. The slot waits TK_QUIET_MS, so nothing is written while a voice may still read.
//   2. loading:  FUNERAL's loader starts again on the slot (ff_clear and ff_attach) and reads the category's banks,
//                a few chunks a frame; each is checked whole.
//   3. ready:    the bank words are handed to the audio, and then the category: from that block on, its notes play.
//
// Another change during 1 or 2 starts again at 1: the audio never sees a part of a category, nor two at once.

#ifndef TRINKET_LOAD_H
#define TRINKET_LOAD_H

#include "funeral_factory.h"
#include "trinket_core.h"

enum { TK_QUIET_MS = 60, TK_READS_MOST = 3, TK_READ_MS_MOST = 12 };
enum { TK_IDLE = 0, TK_QUIET = 1, TK_LOADING = 2, TK_FAILED = 3 };
static_assert((int)FF_STAGING_ROOM == (int)TK_STAGING, "the library leaves the loader's staging room");
static_assert((int)TK_BANK_FRAMES_MOST <= (int)FF_ROOM_MONO, "a bank is one of the loader's samples");

struct TkLoader {
    FfLibrary lib;
    int cat;                        // the category in (or coming into) the slot, -1 none
    tk_u32 phase, quiet_from, began_ms, ready_ms, loads;
    tk_u32 want_seen;               // the audio's note count when last looked at
};

static inline void tk_loader_init(TkLoader* L) {
    ff_clear(&L->lib);
    L->cat = -1;
    L->phase = TK_IDLE;
    L->quiet_from = L->began_ms = L->ready_ms = L->loads = 0;
    L->want_seen = 0;
}

// The banks of the category coming in that are whole (checked), and how many it has.
static inline tk_u32 tk_loader_ready(const TkLoader* L, tk_u32* count) {
    if (count) *count = L->cat >= 0 ? TK_CATEGORY[L->cat].banks : 0u;
    if (L->cat < 0 || L->phase == (tk_u32)TK_QUIET) return 0;
    const TkCategory* c = &TK_CATEGORY[L->cat];
    tk_u32 ready = 0;
    for (tk_u32 b = 0; b < c->banks; ++b) {
        const FfEntry* e = &L->lib.e[c->first_id + b];
        if (e->state == (tk_u32)FF_READY && e->frames == c->bank_frames[b] && !e->stereo) ++ready;
    }
    return ready;
}

// Its banks missing or damaged.
static inline tk_u32 tk_loader_bad(const TkLoader* L) {
    if (L->cat < 0 || L->phase == (tk_u32)TK_QUIET) return 0;
    const TkCategory* c = &TK_CATEGORY[L->cat];
    tk_u32 bad = 0;
    for (tk_u32 b = 0; b < c->banks; ++b)
        if (L->lib.e[c->first_id + b].state >= (tk_u32)FF_MISSING) ++bad;
    return bad;
}

// How far the category coming in has got, 0 to 100 (its chunks read of all).
static inline tk_u32 tk_loader_percent(const TkLoader* L) {
    if (L->cat < 0) return 0;
    if (L->phase == (tk_u32)TK_IDLE) return 100;
    if (L->phase != (tk_u32)TK_LOADING) return 0;
    const TkCategory* c = &TK_CATEGORY[L->cat];
    tk_u32 got = 0, all = 0;
    for (tk_u32 b = 0; b < c->banks; ++b) {
        const FfEntry* e = &L->lib.e[c->first_id + b];
        tk_u32 chunks = (c->bank_frames[b] + 16383u) >> 14;
        all += chunks;
        got += e->state == (tk_u32)FF_READY ? chunks : e->next < chunks ? e->next : chunks;
    }
    tk_u32 p = 0;
    while (all && (p + 1u) * all <= got * 100u && p < 100u) ++p;
    return p;
}

// One frame. `memory` the ask (0 until the base hands it over), `want` the category to hold (-1: keep what is there),
// `disk` the disk mode, `ms` the time. Reads at most TK_READS_MOST chunks and stops after TK_READ_MS_MOST ms of reading.
// Answers 1 when this frame finished loading a category.
static inline tk_u32 tk_loader_step(TkLoader* L, TkShare* sh, tk_u8* memory, int want, tk_u32 disk, tk_u32 ms,
                                    tk_u32 (*clock)(void), FfRead read, void* context, FfEvent* ev) {
    ev->did = FF_DID_NOTHING;
    ev->id = ev->chunk = ev->why = 0;
    ev->answer = 0;
    if (memory == 0) return 0;
    // 1. another category: the audio lets go of the banks first
    if (want >= 0 && want < (int)TK_CATEGORIES && want != L->cat) {
        sh->category = -1;
        for (tk_u32 b = 0; b < (tk_u32)TK_BANKS_MOST; ++b) sh->bank[b] = 0;
        sh->gen = sh->gen + 1u;
        L->cat = want;
        L->phase = TK_QUIET;
        L->quiet_from = ms;
    }
    // 2. quiet long enough: the loader starts again on the slot
    if (L->phase == (tk_u32)TK_QUIET) {
        if (ms - L->quiet_from < (tk_u32)TK_QUIET_MS) return 0;
        ff_clear(&L->lib);
        if (!ff_attach(&L->lib, memory, (ff_u32)TK_SLOT_BYTES)) return 0;
        L->phase = TK_LOADING;
        L->began_ms = ms;
    }
    if (L->phase != (tk_u32)TK_LOADING) return 0;
    const TkCategory* c = &TK_CATEGORY[L->cat];
    ff_u32 wanted[TK_BANKS_MOST];
    for (tk_u32 b = 0; b < c->banks; ++b) wanted[b] = (ff_u32)(c->first_id + b);
    tk_u32 started = clock ? clock() : ms;
    for (tk_u32 r = 0; r < (tk_u32)TK_READS_MOST; ++r) {
        ff_step(&L->lib, wanted, c->banks, disk, ms, read, context, ev);
        if (ev->did != (ff_u32)FF_DID_CHUNK && ev->did != (ff_u32)FF_DID_READY) break;
        if (clock && clock() - started >= (tk_u32)TK_READ_MS_MOST) break;
    }
    tk_u32 count, ready = tk_loader_ready(L, &count);
    if (ready == count) {
        for (tk_u32 b = 0; b < c->banks; ++b) sh->bank[b] = L->lib.e[c->first_id + b].region;
        sh->category = L->cat;                          // last: the banks are there before any note looks for them
        L->phase = TK_IDLE;
        L->ready_ms = ms;
        L->loads = L->loads + 1u;
        return 1;
    }
    if (ready + tk_loader_bad(L) == count) L->phase = TK_FAILED;
    return 0;
}

// The disk mode closed: the loader looks again at what it was reading (and tries a failed category again).
static inline void tk_loader_disk_closed(TkLoader* L) {
    ff_disk_closed(&L->lib);
    if (L->phase == (tk_u32)TK_FAILED) L->phase = TK_LOADING;
}

#endif
