// TRINKET: auxiliary percussion for dusty, sample-driven hip-hop: a drum engine that sounds (docs/drum-engine.md,
// base 63) with ten more values (docs/more-values.md, base 65). The drum keeps the keys, the voices, the play mode's
// cuts, the sequencers, the level, the effect and the saved file; render plays each voice from the category in
// memory (trinket_core.h). The frame function keeps the category the sounds want in memory (trinket_load.h, FUNERAL's
// chunk loader copied unchanged), copies each drum sound's set values for the audio (what a note plays never follows a
// modulated value), applies the page's turns and clicks, and paints the page (trinket_ui.h).
//
// The kit under the drum sound is not heard while it rides TRINKET, and its keys' own settings (pitch, start, end,
// play mode, direction, pan, fade, gain) are left aside: they belong to the kit, and its page is not reachable while
// TRINKET's is up. TRINKET's own values do that work.

#include "build_r6e_card.h"
#include "funeral_factory.h"                            // FUNERAL's chunk loader, copied unchanged
#include "trinket_core.h"
#include "trinket_load.h"
#include "trinket_ui.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_trinket OP1F_NAMED("op1f_card_trinket");

enum { ASK_ENGINE = 0, ASK_MEMORY = 1, FOLDER = 0, FRAME_LEVEL_4 = 40, BLOCK_DRUM = 56, PLACES = 8 };
enum { BUDGET = 40000, VOICE_BYTES = 9188, REFUSED_MS = 15000, STEP_OWN = 1u << 27 };
static_assert(sizeof(TkVoice) <= (unsigned)VOICE_BYTES, "the recipe's voice_bytes holds a voice");
static_assert((int)TK_BEGINS == (int)OP1F_VOICE_BEGINS && (int)TK_ENDS == (int)OP1F_VOICE_ENDS &&
              (int)TK_FRESH == (int)OP1F_VOICE_FRESH && (int)TK_CUT == (int)OP1F_VOICE_CUT, "event bits");
static_assert((int)UI_DOWN == (int)OP1F_DOWN && (int)UI_UP == (int)OP1F_UP && (int)UI_TURN == (int)OP1F_TURN &&
              (int)UI_DOWN_SHIFT == (int)OP1F_DOWN_SHIFT, "key events");
static_assert((int)PLACES == (int)TK_PLACES && (int)OP1F_DRUM_VOICES == 8, "the drum's sounds and voices");

#define LOG_FILE "../src/main/trinket.cpp"

static TkShare share;                                   // render's; the frame writes the loader's and the set words

// CPU cycles of a sounding voice's blocks (interrupts included), playing and a note's first: the worst, how many, how
// many over the budget, and their sum (in 64s, for the average). Written by render, read by the page and the log;
// render clears them when the page asks (Help's DIAGNOSTICS, a click of the orange knob).
struct Cost { volatile u32 worst, blocks, over, sum; };
static Cost cost[2];
static volatile u32 clear_asked;
static u32 clear_done;

static inline u32 cycles() {
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
}

// The values a block hands render, or their starts (a base before 65 hands none: it would not load the pack).
static inline const int* values_of(const Op1fDrumVoiceBlock* now) {
    u32 count = 0;
    const int* more = op1f_more_of_drum_voice(now, &count);
    return count >= (u32)TK_VALUES ? more : TK_VALUE_REST;
}

extern "C" unsigned trinket_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("trinket_render");
extern "C" unsigned trinket_render(const Op1fDrumVoiceBlock* now) {
    if (now->bytes < (u32)BLOCK_DRUM || now->voice >= 8u || now->state == 0 || now->slot >= (u32)PLACES) {
        for (u32 k = 0; k < 2u * (u32)TK_FRAMES; ++k) now->out[k] = 0;
        return 0;
    }
    u32 began = cycles();
    TkVoice* v = (TkVoice*)now->state;
    const int* more = values_of(now);
    int heard[TK_HEARD];
    heard[TK_PITCH] = more[TK_V_PITCH];
    heard[TK_DAMP] = more[TK_V_DAMP];
    heard[TK_AGE] = more[TK_V_AGE];
    heard[TK_ATTACK] = more[TK_V_ATTACK];
    heard[TK_DYNAMICS] = more[TK_V_DYNAMICS];
    heard[TK_SPACE] = more[TK_V_SPACE];
    u32 e = now->events, was = (u32)v->sounding;
    if (e & (u32)OP1F_VOICE_FRESH) tk_reset(v);
    if (e & (u32)OP1F_VOICE_CUT) tk_cut(v);
    if (e & (u32)OP1F_VOICE_BEGINS) {
        TkSet set;
        if ((share.known >> now->slot) & 1u) set = share.set[now->slot];
        else { set.category = more[TK_V_SOURCE]; set.mode = more[TK_V_MODE]; set.reverse = more[TK_V_REVERSE]; set.stretch = more[TK_V_STRETCH]; }
        tk_begin(v, &share, &set, heard, (int)now->key, (int)((u32)now->velocity >> 24), STEP_OWN, now->period, TK_PAN_CENTRE);
        share.last_key = now->key;
        share.last_place = now->slot;
        share.last_velocity = (u32)now->velocity >> 24;
    }
    if (e & (u32)OP1F_VOICE_ENDS) tk_let_go(v);
    int alive = tk_block(v, &share, heard, now->out);
    share.level[now->voice] = alive ? v->loudest : 0u;
    share.voice_key[now->voice] = now->key;
    share.voice_place[now->voice] = now->slot;
    u32 took = cycles() - began;
    if (clear_done != clear_asked) {
        clear_done = clear_asked;
        for (u32 i = 0; i < 2u; ++i) cost[i].worst = cost[i].blocks = cost[i].over = cost[i].sum = 0;
    }
    u32 begins = e & (u32)OP1F_VOICE_BEGINS;
    if (!was && !alive && !begins) return (unsigned)alive;     // a silent voice: not counted
    Cost* c = &cost[begins ? 1 : 0];
    if (took > c->worst) c->worst = took;
    c->blocks = c->blocks + 1u;
    c->sum = c->sum + (took >> 6);
    if (took > (u32)BUDGET) c->over = c->over + 1u;
    return (unsigned)alive;
}

// ---------------------------------------------------------------- the display thread

// A cost's average a block, without a division (the base offers none): its sum (in 64s) over its blocks, by halves.
static u32 mean_of(const Cost* c) {
    u32 sum = c->sum, n = c->blocks, q = 0;
    if (!n) return 0;
    for (int bit = 31; bit >= 0; --bit)
        if ((sum >> bit) >= n) { sum -= n << bit; q |= 1u << bit; }
    return q << 6;
}

static TkLoader loader;
static u32 disk_was, said, stood, loader_ready, logged_blocks, logged_ms;
static volatile u32 shown_where, shown_how;
static TkKeys keys;                                     // written by input
static int taken[8], categories_taken, sound_turns_taken;
static u32 modes_taken, reverses_taken, loads_taken, sounds_was;

extern "C" int trinket_input(const Op1fInput* e) OP1F_NAMED("trinket_input");
extern "C" int trinket_input(const Op1fInput* e) {
    return tk_ui_key(&keys, e->what, e->key, e->turn, e->mine, e->shift);
}

extern "C" void trinket_shown(unsigned where, unsigned how) OP1F_NAMED("trinket_shown");
extern "C" void trinket_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static inline int get_value(u32 place, u32 i, int* value) { return op1f_more_get(&op1f_card_trinket, ASK_ENGINE, place, i, value); }
static inline void set_value(u32 place, u32 i, int value) {
    int low = TK_VALUE_LOW[i], high = TK_VALUE_HIGH[i];
    op1f_more_set(&op1f_card_trinket, ASK_ENGINE, place, i, value < low ? low : value > high ? high : value);
}

// Each drum sound's set values, for the audio: what a note plays comes from them, never from moved values.
static void sets_frame() {
    u32 known = 0;
    for (u32 slot = 0; slot < (u32)PLACES; ++slot) {
        int s[4];
        static const u32 index[4] = {TK_V_SOURCE, TK_V_MODE, TK_V_REVERSE, TK_V_STRETCH};
        u32 ok = 1;
        for (u32 i = 0; i < 4u && ok; ++i) if (get_value((u32)OP1F_PLACE_DRUM + slot, index[i], &s[i]) != 0) ok = 0;
        if (!ok) continue;
        TkSet* t = &share.set[slot];
        t->category = s[0];
        t->mode = s[1];
        t->reverse = s[2];
        t->stretch = s[3];
        known |= 1u << slot;
    }
    share.known = known;
}

// The page's turns and clicks, applied to the drum sound whose page is up. The base keeps every value with the sound.
static void turns_frame(u32 where, u32 how) {
    u32 up = (how & (u32)OP1F_SHOWN_UP) && where >= (u32)OP1F_PLACE_DRUM && where < (u32)OP1F_PLACE_DRUM + (u32)PLACES;
    static const u32 index[8] = {TK_V_SOURCE, TK_V_PITCH, TK_V_DAMP, TK_V_AGE, TK_V_STRETCH, TK_V_ATTACK, TK_V_DYNAMICS, TK_V_SPACE};
    for (u32 k = 0; k < 8u; ++k) {
        int detents = (keys.turns[k] - taken[k]) >> 10;
        if (!detents) continue;
        taken[k] += detents * 1024;
        int value = 0;
        if (!up || get_value(where, index[k], &value) != 0) continue;
        set_value(where, index[k], tk_turned(index[k], value, detents));
    }
    int clicks = keys.categories - categories_taken;
    categories_taken += clicks;
    u32 modes = keys.modes - modes_taken, reverses = keys.reverses - reverses_taken, loads = keys.loads - loads_taken;
    modes_taken += modes;
    reverses_taken += reverses;
    loads_taken += loads;
    int value = 0;
    if (up && clicks && get_value(where, TK_V_SOURCE, &value) == 0) {       // round the eight, either way
        value += clicks;
        while (value < 0) value += TK_CATEGORIES;
        while (value >= TK_CATEGORIES) value -= TK_CATEGORIES;
        set_value(where, TK_V_SOURCE, value);
    }
    if (up && (modes & 1u) && get_value(where, TK_V_MODE, &value) == 0) set_value(where, TK_V_MODE, value ? 0 : 1);
    if (up && (reverses & 1u) && get_value(where, TK_V_REVERSE, &value) == 0) set_value(where, TK_V_REVERSE, value ? 0 : 1);
    // the factory sounds' list: the dark blue knob a sound a detent; the orange knob's click sets it
    if (keys.sounds && !sounds_was) sound_turns_taken = 0;
    sounds_was = keys.sounds;
    if (up && loads) {
        int at = (keys.sound_turns - sound_turns_taken) >> 10;
        at = at < 0 ? 0 : at >= TK_SOUNDS ? TK_SOUNDS - 1 : at;
        const TkSound* s = &TK_SOUND[at];
        for (u32 i = 0; i < (u32)TK_VALUES; ++i)
            if (!(i == (u32)TK_V_SOURCE && s->values[i] == TK_SOUND_KEEP)) set_value(where, i, s->values[i]);
        op1f_log(3, LOG_FILE, 5, "trinket: factory sound %d on drum %u", at, where - (u32)OP1F_PLACE_DRUM);
    }
}

static int library_read(void* context, const char* name, void* buffer, ff_u32 room) {
    (void)context;
    return op1f_read(&op1f_card_trinket, FOLDER, name, buffer, room);
}

static u32 clock_ms() { return op1f_ms(); }

// The category to hold: the shown drum sound's; else the last note's (a sequencer playing another drum sound); else,
// when nothing is in yet, the first drum sound riding TRINKET.
static int wanted(u32 where, u32 how) {
    int value = -1;
    if ((how & (u32)OP1F_SHOWN_UP) && get_value(where, TK_V_SOURCE, &value) == 0) return value;
    if (share.wanted != loader.want_seen && share.want) {
        loader.want_seen = share.wanted;
        return (int)share.want - 1;
    }
    loader.want_seen = share.wanted;
    if (loader.cat < 0)
        for (u32 slot = 0; slot < (u32)PLACES; ++slot)
            if (get_value((u32)OP1F_PLACE_DRUM + slot, TK_V_SOURCE, &value) == 0) return value;
    return -1;
}

static void load(const Op1fFrame* now, u32 where, u32 how) {
    if (!loader_ready) { tk_loader_init(&loader); share.category = -1; loader_ready = 1; }
    tk_u8* memory = (tk_u8*)op1f_memory(&op1f_card_trinket, ASK_MEMORY);
    u32 disk = now->disk;
    if (disk) disk_was = 1;
    else if (disk_was) { disk_was = 0; said = 0; tk_loader_disk_closed(&loader); }
    int want = wanted(where, how);
    if (want < 0 && loader.cat < 0) return;
    FfEvent ev;
    if (tk_loader_step(&loader, &share, memory, want, disk, op1f_ms(), &clock_ms, &library_read, 0, &ev))
        op1f_log(3, LOG_FILE, 1, "trinket: %s in memory, %u bytes, loaded in %u ms", TK_CATEGORY_NAME[loader.cat],
                 loader.lib.used, loader.ready_ms - loader.began_ms);
    if (cost[1].blocks != logged_blocks && op1f_ms() - logged_ms >= 10000u) {    // while notes are being played
        logged_ms = op1f_ms();
        logged_blocks = cost[1].blocks;
        op1f_log(3, LOG_FILE, 3, "trinket: cycles, playing: average %u, worst %u, %u of %u over budget", mean_of(&cost[0]),
                 cost[0].worst, cost[0].over, cost[0].blocks);
        op1f_log(3, LOG_FILE, 4, "trinket: cycles, a note's first block: average %u, worst %u, %u of %u over budget",
                 mean_of(&cost[1]), cost[1].worst, cost[1].over, cost[1].blocks);
    }
    if (!said && (ev.did == FF_DID_MISSING || ev.did == FF_DID_BAD || ev.did == FF_DID_NO_ROOM)) {
        said = 1;
        op1f_log(2, LOG_FILE, 2, "trinket: bank %u not loaded: did %u, reason %u, chunk %u, read %d", ev.id, ev.did, ev.why,
                 ev.chunk, ev.answer);
    }
}

// ---------------------------------------------------------------- the page

static TkPainted painted[2];
static int mode_was = -1;
static u32 mode_known, flash_until, frames_seen;
static unsigned trace[UI_TRACE];

static void paint(const Op1fFrame* now, u32 where, u32 how) {
    TkView view;
    int value = 0;
    for (u32 i = 0; i < (u32)TK_VALUES; ++i) {
        u32 discrete = i == (u32)TK_V_SOURCE || i == (u32)TK_V_MODE || i == (u32)TK_V_REVERSE || i == (u32)TK_V_STRETCH;
        int got = discrete ? get_value(where, i, &value) : op1f_more_heard(&op1f_card_trinket, ASK_ENGINE, where, i, &value);
        view.value[i] = got == 0 ? value : TK_VALUE_REST[i];
    }
    view.shift = now->shift;
    view.off = 0;
    view.help = keys.help;
    view.help_page = keys.help_page;
    view.sounds = keys.sounds;
    int at = (keys.sound_turns - sound_turns_taken) >> 10;
    view.sound_at = (unsigned)(at < 0 ? 0 : at >= TK_SOUNDS ? TK_SOUNDS - 1 : at);
    clear_asked = keys.clear;
    tk_u8* memory = (tk_u8*)op1f_memory(&op1f_card_trinket, ASK_MEMORY);
    view.waiting = memory == 0;
    view.refused = memory == 0 && op1f_ms() > (u32)REFUSED_MS;
    int cat = view.value[TK_V_SOURCE];
    view.ready = share.category == cat;
    view.loading = view.ready ? -1 : cat;
    view.percent = loader.cat == cat ? tk_loader_percent(&loader) : 0u;
    view.bad = loader.cat == cat && loader.phase == (u32)TK_FAILED ? tk_loader_bad(&loader) + 1u : 0u;
    // the keys: the last struck on this sound, those sounding, the level over the last frames
    u32 slot = where - (u32)OP1F_PLACE_DRUM;
    view.key = share.last_place == slot && share.wanted ? (int)share.last_key : -1;
    // LOCKED or HUMAN just changed (the tan knob's click): said in large letters for about a second
    if (view.value[TK_V_MODE] != mode_was) { mode_was = view.value[TK_V_MODE]; flash_until = frames_seen + (mode_known ? 45u : 0u); mode_known = 1; }
    view.flash = frames_seen < flash_until ? 1u + (unsigned)view.value[TK_V_MODE] : 0u;
    ++frames_seen;
    view.velocity = share.last_velocity;
    u32 sum = 0;
    for (u32 k = 0; k < (u32)TK_KEYS; ++k) view.lit[k] = 0;
    for (u32 voice = 0; voice < 8u; ++voice) {
        u32 level = share.level[voice];
        if (!level || share.voice_place[voice] != slot || share.voice_key[voice] >= (u32)TK_KEYS) continue;
        u32 light = tk_light_of(level);
        if (light > view.lit[share.voice_key[voice]]) view.lit[share.voice_key[voice]] = light;
        sum += level;
    }
    for (u32 i = 0; i + 1u < (u32)UI_TRACE; ++i) trace[i] = trace[i + 1u];
    trace[UI_TRACE - 1] = tk_trace_of(sum);
    for (u32 i = 0; i < (u32)UI_TRACE; ++i) view.trace[i] = trace[i];
    for (u32 i = 0; i < 2u; ++i) {
        view.worst[i] = cost[i].worst;
        view.mean[i] = mean_of(&cost[i]);
        view.over[i] = cost[i].over;
        view.blocks[i] = cost[i].blocks;
    }
    view.load_ms = loader.ready_ms - loader.began_ms;
    view.loads = loader.loads;
    view.used_kb = loader.lib.used >> 10;
    view.budget = BUDGET;
    view.ask = TK_SLOT_BYTES;
    view.voice_bytes = VOICE_BYTES;
    u32 picture = op1f_frame_picture(now) & 1u;
    tk_paint(now->canvas, &view, &painted[picture], op1f_frame_held(now));
    op1f_page_hold(&op1f_card_trinket, 0);              // the next frame keeps this picture unless the base draws it whole
}

extern "C" void trinket_frame(const Op1fFrame* now) OP1F_NAMED("trinket_frame");
extern "C" void trinket_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!stood && op1f_page_stand_in(&op1f_card_trinket, ASK_ENGINE, 0)) stood = 1;
    u32 how = shown_how, where = shown_where;
    sets_frame();
    turns_frame(where, how);
    load(now, where, how);
    if (!(how & (u32)OP1F_SHOWN_UP)) { keys.help = 0; keys.sounds = 0; }    // the page left: Help and the list close
    if (now->page == &op1f_card_trinket && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP) &&
        where >= (u32)OP1F_PLACE_DRUM && where < (u32)OP1F_PLACE_DRUM + (u32)PLACES)
        paint(now, where, how);
}
