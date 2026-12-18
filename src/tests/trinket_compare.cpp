// TRINKET's engine against the integration's reference (git tag trinket-phase2-reference), bit for bit: the engine as
// the computer compiles it, and the pack's own Blackfin code, its instructions run one by one (tools/bfin_to_c.py,
// TRANSMISSION's). Built and run by tests/trinket_compare.py, which lays REF_CORE, code.inc and the image's addresses
// ready. REEL's reel_compare.cpp is the model.
//
//   trinket_compare host N BANKS       N random lives of up to eight voices, the host build against the reference's
//   trinket_compare blackfin N BANKS   the same through trinket_render's Blackfin code, against the host, with counts
//   trinket_compare scenario 0 BANKS   the worst cases, with the model's cycles and where they go
// The counts are a model of the code (instructions, and the stalls its order fixes; TRANSMISSION's), not the unit's
// cycles: the unit adds its caches' misses and the interrupts that come during a block (REEL's ran about 2x the model).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ref {
#include REF_CORE
}
#undef TRINKET_CORE_H
#undef TRINKET_MAP_H
#undef TRINKET_TABLES_H
namespace now {
#include "../trinket_core.h"
}

typedef unsigned int u32;

// ---------------------------------------------------------------- the Blackfin code (TRANSMISSION's machine)
#include "image.h"
enum : u32 { MEM = 1u << 23, STOP = 0xfffffff0u, OUT = 0x200000u, MORE = 0x210040u, BLOCK = 0x210100u, VOICE0 = 0x220000u,
             STACK = 0x3f0000u, SLOT = 0x400000u, IMAGE_END = 0x200000u };
static unsigned char mem[MEM];
struct Counts { u32 n, mul, mul16, load, pointer, taken, missed, jumps, calls, loops, lines; };
static struct Machine {
    u32 R0, R1, R2, R3, R4, R5, R6, R7, P0, P1, P2, P3, P4, P5, P6, P7, I0, I1, I2, I3, M0, M1, M2, M3, B0, B1, B2, B3;
    u32 RETS, LC0, LC1, LT0, LT1, LB0, LB1, CYCLES, CC;
    Counts N;
} m;
static u32 epoch = 1, touched[MEM >> 5], hits[1 << 17];
static u32 low_stack = 0xffffffffu;
static void trap(u32 pc) { printf("the Blackfin code left what is known, at %x\n", pc); exit(3); }
static inline void touch(u32 a, u32 size) {
    if (a >= MEM || (a & (size - 1))) { printf("a bad address: %x (%u bytes)\n", a, size); exit(3); }
    if (touched[a >> 5] != epoch) { touched[a >> 5] = epoch; ++m.N.lines; }
}
static inline u32 ld32(u32 a) { touch(a, 4); u32 v; memcpy(&v, mem + a, 4); return v; }
static inline u32 ld16(u32 a) { touch(a, 2); unsigned short v; memcpy(&v, mem + a, 2); return v; }
static inline u32 ld8(u32 a) { touch(a, 1); return mem[a]; }
static inline void st32(u32 a, u32 v) { touch(a, 4); memcpy(mem + a, &v, 4); if (a > STACK - 4096u && a < STACK && a < low_stack) low_stack = a; }
static inline void st16(u32 a, u32 v) { touch(a, 2); memcpy(mem + a, &v, 2); }
static inline void st8(u32 a, u32 v) { touch(a, 1); mem[a] = (unsigned char)v; }
static inline u32 shl(u32 a, u32 n) { return n > 31 ? 0 : a << n; }
static inline u32 shr(u32 a, u32 n) { return n > 31 ? 0 : a >> n; }
static inline u32 signbits(u32 a) { u32 n = 0; while (n < 31 && ((a >> 31) == ((a >> (30 - n)) & 1u))) ++n; return n; }
static inline u32 sar(u32 a, u32 n) { return (u32)((int)a >> (n > 31 ? 31 : n)); }
#define HIT(i) ++hits[i];
#include "code.inc"

static u32 model(const Counts& c) { return c.n + c.load + c.pointer + 4 * (c.taken + c.jumps + c.calls) + 8 * c.missed; }
static void poke(u32 a, u32 v) { memcpy(mem + a, &v, 4); }
static u32 peek(u32 a) { u32 v; memcpy(&v, mem + a, 4); return v; }

// trinket_render's own lines (trinket.cpp), for each host build: the set values from the share when known, else the
// block's; then the events, then the block.
#define HOST_RENDER(NS)                                                                                                  \
    static int render_##NS(NS::TkVoice* v, NS::TkShare* sh, const int* more, u32 slot, u32 voice, u32 key, u32 vel,     \
                           u32 ev, u32 period, int* out) {                                                               \
        int heard[NS::TK_HEARD] = {more[NS::TK_V_PITCH], more[NS::TK_V_DAMP], more[NS::TK_V_AGE], more[NS::TK_V_ATTACK], \
                                   more[NS::TK_V_DYNAMICS], more[NS::TK_V_SPACE]};                                       \
        if (ev & 4u) NS::tk_reset(v);                                                                                    \
        if (ev & 8u) NS::tk_cut(v);                                                                                      \
        if (ev & 1u) {                                                                                                   \
            NS::TkSet set;                                                                                               \
            if ((sh->known >> slot) & 1u) set = sh->set[slot];                                                           \
            else { set.category = more[NS::TK_V_SOURCE]; set.mode = more[NS::TK_V_MODE]; set.reverse = more[NS::TK_V_REVERSE]; set.stretch = more[NS::TK_V_STRETCH]; } \
            NS::tk_begin(v, sh, &set, heard, (int)key, (int)vel, 1u << 27, period, NS::TK_PAN_CENTRE);                   \
            sh->last_key = key; sh->last_place = slot; sh->last_velocity = vel;                                          \
        }                                                                                                                \
        if (ev & 2u) NS::tk_let_go(v);                                                                                   \
        int alive = NS::tk_block(v, sh, heard, out);                                                                     \
        sh->level[voice] = alive ? v->loudest : 0u; sh->voice_key[voice] = key; sh->voice_place[voice] = slot;          \
        return alive;                                                                                                    \
    }
HOST_RENDER(ref)
HOST_RENDER(now)

static void blackfin(u32 slot, u32 voice, const int* more, u32 key, u32 vel, u32 ev, u32 period) {
    memcpy(mem + MORE, more, 4 * now::TK_VALUES);
    u32 block[16] = {64, slot, voice, 128, 88200, OUT, MORE, 1u << 27, vel << 24, ev, period, 1, VOICE0 + voice * VOICE_BYTES, key,
                     MORE, (u32)now::TK_VALUES};
    memcpy(mem + BLOCK, block, sizeof block);
    ++epoch;
    memset(&m.N, 0, sizeof m.N);
    m.R0 = BLOCK;
    m.P6 = STACK - 64;
    m.RETS = STOP;
    m.LC0 = m.LC1 = 0;
    run(RENDER);
}

// ---------------------------------------------------------------- the banks, in both memories

static std::string folder;
static std::vector<short> bank_data[now::TK_CATEGORIES][now::TK_BANKS_MOST];
static int on_blackfin, placed = -1;
static u32 bank_at[now::TK_BANKS_MOST];

static ref::TkShare rs;
static now::TkShare ns;
static ref::TkVoice rv[8];
static now::TkVoice nv[8];

static void load(int c) {
    const now::TkCategory& cat = now::TK_CATEGORY[c];
    u32 at = now::TK_STAGING;
    for (u32 b = 0; b < cat.banks; ++b) {
        std::vector<short>& d = bank_data[c][b];
        if (d.empty()) {
            static const char* const lower[8] = {"chime", "block", "bell", "shake", "scrape", "jingle", "skin", "junk"};
            char name[64];
            snprintf(name, sizeof name, "/%s_b%u.raw", lower[c], b);
            FILE* f = fopen((folder + name).c_str(), "rb");
            if (!f) { printf("no %s\n", name); exit(2); }
            d.resize(cat.bank_frames[b]);
            if (fread(d.data(), 2, d.size(), f) != d.size()) { printf("%s is short\n", name); exit(2); }
            fclose(f);
        }
        if (on_blackfin) memcpy(mem + SLOT + at, d.data(), d.size() * 2);
        bank_at[b] = at;
        at += ((u32)d.size() * 2u + 31u) & ~31u;
    }
    placed = c;
}

// The category in memory as the loader leaves it: whole (c), or -1 while another comes in (its generation counted on).
static void set_category(int c) {
    if (c >= 0 && placed != c) load(c);
    for (u32 b = 0; b < (u32)now::TK_BANKS_MOST; ++b) {
        bool there = c >= 0 && b < now::TK_CATEGORY[c].banks;
        rs.bank[b] = ns.bank[b] = there ? bank_data[c][b].data() : 0;
        if (on_blackfin) poke(SHARE + OFF_BANK + 4u * b, there ? SLOT + bank_at[b] : 0u);
    }
    rs.category = ns.category = c;
    if (on_blackfin) poke(SHARE + OFF_CATEGORY, (u32)c);
}
static void bump() {
    rs.gen = rs.gen + 1u;
    ns.gen = ns.gen + 1u;
    if (on_blackfin) poke(SHARE + OFF_GEN, peek(SHARE + OFF_GEN) + 1u);
}
static void set_known(u32 slot, const int* more, bool known) {
    now::TkSet s = {more[now::TK_V_SOURCE], more[now::TK_V_MODE], more[now::TK_V_REVERSE], more[now::TK_V_STRETCH]};
    ref::TkSet r = {s.category, s.mode, s.reverse, s.stretch};
    rs.set[slot] = r;
    ns.set[slot] = s;
    rs.known = ns.known = known ? 1u << slot : 0u;
    if (on_blackfin) {
        memcpy(mem + SHARE + OFF_SET + slot * SET_BYTES, &s, sizeof s);
        poke(SHARE + OFF_KNOWN, known ? 1u << slot : 0u);
    }
}

static u32 rng;
static u32 roll(u32 n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (u32)(((unsigned long long)rng * n) >> 32); }

// One voice's block through all three; compares; returns the model's count (0 without the Blackfin).
static int out_a[256], out_b[256];
static u32 one(u32 slot, u32 v, const int* more, u32 key, u32 vel, u32 ev, u32 period, const char* where, int* alive) {
    int a = render_ref(&rv[v], &rs, more, slot, v, key, vel, ev, period, out_a);
    int b = render_now(&nv[v], &ns, more, slot, v, key, vel, ev, period, out_b);
    if (a != b) { printf("%s voice %u: sounding %d, the reference %d\n", where, v, b, a); exit(1); }
    for (int i = 0; i < 256; ++i)
        if (out_a[i] != out_b[i]) { printf("%s voice %u word %d: %d, the reference %d (event %u)\n", where, v, i, out_b[i], out_a[i], ev); exit(1); }
    *alive = b;
    if (!on_blackfin) return 0;
    blackfin(slot, v, more, key, vel, ev, period);
    const int* got = (const int*)(mem + OUT);
    for (int i = 0; i < 256; ++i)
        if (got[i] != out_b[i]) { printf("%s voice %u word %d: the Blackfin code %d, the host %d (event %u)\n", where, v, i, got[i], out_b[i], ev); exit(1); }
    if ((int)m.R0 != b) { printf("%s voice %u: the Blackfin code answers %d, the host %d\n", where, v, (int)m.R0, b); exit(1); }
    return model(m.N);
}

static unsigned char start[IMAGE_END];
static void reset() {
    memset(&rs, 0, sizeof rs);
    memset(&ns, 0, sizeof ns);
    memset(rv, 0, sizeof rv);
    memset(nv, 0, sizeof nv);
    rs.category = ns.category = -1;
    if (on_blackfin) {
        memcpy(mem, start, sizeof start);
        memset(mem + VOICE0, 0, 8u * VOICE_BYTES);
        poke(SHARE + OFF_CATEGORY, 0xffffffffu);
    }
}

struct Sum { unsigned long long model, n; u32 most, blocks, over; };
static void add(Sum* s, u32 c, u32 budget) { s->model += c; s->n += m.N.n; ++s->blocks; s->over += c > budget; if (c > s->most) s->most = c; }
static u32 period_of(u32 bpm) { return (u32)(60.0 / bpm / 96.0 * 44100.0 * 262144.0); }

static void lives(int count) {
    Sum sum[2];
    memset(sum, 0, sizeof sum);
    unsigned long long blocks = 0;
    for (int life = 0; life < count; ++life) {
        rng = (0x9E3779B9u * (u32)(life + 1)) | 1u;
        for (int i = 0; i < 4; ++i) roll(2);
        reset();
        int c = (int)roll(8);
        set_category(c);
        auto pick = [&](int top, int zero) { return roll(zero) == 0 ? 0 : roll(4) == 0 ? (roll(2) ? top : 0) : (int)roll((u32)top + 1); };
        static const int ages[6] = {0, 25, 50, 75, 100, -1};
        int more[now::TK_VALUES];
        more[now::TK_V_SOURCE] = c;
        more[now::TK_V_PITCH] = roll(3) ? 50 : (int)roll(101);
        more[now::TK_V_DAMP] = pick(100, 3);
        int age = ages[roll(6)];
        more[now::TK_V_AGE] = age < 0 ? (int)roll(101) : age;
        more[now::TK_V_VARIATION] = (int)roll(101);
        more[now::TK_V_ATTACK] = roll(2) ? 50 : (int)roll(101);
        more[now::TK_V_DYNAMICS] = roll(2) ? 50 : (int)roll(101);
        more[now::TK_V_SPACE] = pick(100, 2);
        more[now::TK_V_MODE] = (int)roll(2);
        more[now::TK_V_REVERSE] = roll(5) == 0;
        more[now::TK_V_STRETCH] = roll(3) ? 100 : 50 + 5 * (int)roll(31);
#ifdef LIVES_AT_100
        more[now::TK_V_STRETCH] = 100;                   // --stretch-at-rest: against a reference with another STRETCH
#endif
        u32 slot = roll(8);
        set_known(slot, more, roll(4) != 0);
        u32 voices = 1u + roll(8), length = life % 20 == 3 ? 4000u : 100u + roll(900), period = roll(3) ? period_of(70 + roll(80)) : 0u;
        u32 key[8], down[8] = {0}, gone = 0;
        for (u32 v = 0; v < voices; ++v) key[v] = roll(24);
        for (u32 t = 0; t < length; ++t) {
            // the loader replacing the category: its generation counts on, it is empty a while, then whole again
            if (!gone && roll(900) == 0) { bump(); set_category(-1); gone = 2 + roll(40); }
            else if (gone && --gone == 0) set_category(c);
            if (roll(60) == 0) {                                   // a value moved (an LFO, a hand)
                int i = 1 + (int)roll(7);
                more[i] = i == now::TK_V_VARIATION ? more[i] : (int)roll(101);
            }
            if (roll(400) == 0) period = period_of(60 + roll(120));
            for (u32 v = 0; v < voices; ++v) {
                u32 ev = 0;
                if (t == 2u * v) { ev = 5; down[v] = 1; }
                else if (t > 2u * v) {
                    u32 r = roll(1000);
                    if (r < 14) { ev = r < 2 ? 9 : 1; down[v] = 1; key[v] = roll(24); }
                    else if (r < 16) ev = 8;
                    else if (down[v] && r < 30) { ev = 2; down[v] = 0; }
                }
                char where[64];
                snprintf(where, sizeof where, "life %d block %u", life, t);
                u32 sounding = (u32)nv[v].sounding;
                int alive;
                u32 cyc = one(slot, v, more, key[v], 1 + roll(127), ev, period, where, &alive);
                ++blocks;
                if (on_blackfin && (sounding || (ev & 1))) add(&sum[ev & 1 ? 1 : 0], cyc, 40000u);
            }
        }
    }
    printf("%s: %d lives, %llu voice blocks, all equal to the reference's\n", on_blackfin ? "blackfin" : "host", count, blocks);
    static const char* const name[2] = {"playing", "new note"};
    if (on_blackfin)
        for (int k = 0; k < 2; ++k)
            if (sum[k].blocks)
                printf("  %-9s %7u blocks: instructions %6.0f, model %6.0f mean, %6u most, %u over 40,000\n", name[k], sum[k].blocks,
                       (double)sum[k].n / sum[k].blocks, (double)sum[k].model / sum[k].blocks, sum[k].most, sum[k].over);
}

// The worst cases. Each: eight voices, one per key in turn, struck again and again; the model's mean and most for a
// playing block and a note's first; for the last, where its instructions go.
static void scenario() {
    struct Step { const char* name; int category, age, space, damp, mode, keys[4]; u32 every; int stretch; };
    static const Step steps[] = {
        {"BLOCK strike, dry", 1, 0, 0, 0, 0, {0, 4, 7, 12}, 40},
        {"BLOCK strike, AGE 100, SPACE 100", 1, 100, 100, 0, 0, {0, 4, 7, 12}, 40},
        {"CHIME cascades, dry", 0, 0, 0, 0, 1, {19, 20, 21, 23}, 220},
        {"CHIME cascades, SPACE 100", 0, 0, 100, 0, 1, {19, 20, 21, 23}, 220},
        {"CHIME cascades, AGE 100, SPACE 100", 0, 100, 100, 0, 1, {19, 20, 21, 23}, 220},
        {"CHIME sweeps and rolls held, dry", 0, 0, 0, 0, 0, {12, 14, 16, 18}, 300},
        {"JINGLE rolls and gestures, 100/100", 5, 100, 100, 0, 1, {12, 19, 20, 21}, 90},
        {"SKIN gestures, 100/100", 6, 100, 100, 0, 1, {19, 21, 23, 20}, 70},
        {"SHAKE bursts, 100/100, DAMP 40", 3, 100, 100, 40, 1, {19, 20, 21, 22}, 60},
        {"CHIME cascades, STRETCH 50, 100/100", 0, 100, 100, 0, 1, {19, 20, 21, 23}, 220, 50},
        {"CHIME cascades, STRETCH 200, 100/100", 0, 100, 100, 0, 1, {19, 20, 21, 23}, 220, 200},
        {"CHIME rolls, 100/100", 0, 100, 100, 0, 1, {12, 13, 15, 18}, 300, 100},
        {"CHIME rolls, STRETCH 50, 100/100", 0, 100, 100, 0, 1, {12, 13, 15, 18}, 300, 50},
        {"CHIME rolls, STRETCH 200, 100/100", 0, 100, 100, 0, 1, {12, 13, 15, 18}, 300, 200},
        {"JINGLE rolls, STRETCH 200, 100/100", 5, 100, 100, 0, 1, {13, 14, 15, 16}, 90, 200},
        {"SCRAPE runs, STRETCH 200, 100/100", 4, 100, 100, 0, 1, {5, 11, 16, 7}, 90, 200},
        {"every category's gestures, 100/100", -1, 100, 100, 0, 1, {19, 20, 21, 22}, 50},
        {"every category's rolls, STRETCH 200, 100/100", -1, 100, 100, 0, 1, {13, 15, 20, 22}, 60, 200},
    };
    static u32 per_fn[1 << 10];
    const u32 functions = sizeof FUNCTIONS / sizeof FUNCTIONS[0];
    for (const Step& st : steps) {
        Sum play = {}, first = {};
        bool last = &st == &steps[sizeof steps / sizeof steps[0] - 1];
        if (last) memset(hits, 0, sizeof hits);
        int cats[8], n = 0;
        if (st.category >= 0) cats[n++] = st.category;
        else for (int c = 0; c < 8; ++c) cats[n++] = c;
        for (int ci = 0; ci < n; ++ci) {
            reset();
            set_category(cats[ci]);
            int more[now::TK_VALUES] = {cats[ci], 50, st.damp, st.age, 100, 50, 50, st.space, st.mode, 0, st.stretch ? st.stretch : 100};
            set_known(0, more, true);
            rng = 12345u;
            for (u32 t = 0; t < 1500u; ++t)
                for (u32 v = 0; v < 8u; ++v) {
                    u32 ev = t % st.every == v * (st.every / 8u) ? (t ? 1u : 5u) : 0u;
                    int key = st.keys[(t / st.every + v) & 3u];
                    if (now::TK_CATEGORY[cats[ci]].keys[key] < 0) key = 0;
                    u32 sounding = (u32)nv[v].sounding;
                    int alive;
                    u32 c = one(0, v, more, (u32)key, 110, ev, period_of(92), st.name, &alive);
                    if (sounding || (ev & 1)) add(ev & 1 ? &first : &play, c, 40000u);
                }
        }
        printf("  %-38s playing: model %6.0f mean, %6u most, %u over; a note's first block %6u most\n", st.name,
               play.blocks ? (double)play.model / play.blocks : 0.0, play.most, play.over, first.most);
        if (last) {
            memset(per_fn, 0, sizeof per_fn);
            for (u32 i = 0; i < sizeof code_addresses / 4; ++i) {
                u32 f = 0;
                while (f + 1 < functions && FUNCTIONS[f + 1].at <= code_addresses[i]) ++f;
                per_fn[f] += hits[i];
            }
            unsigned long long all = 0;
            for (u32 f = 0; f < functions; ++f) all += per_fn[f];
            for (u32 f = 0; f < functions; ++f)
                if (per_fn[f] * 100ull >= all)
                    printf("      %5.1f %%  %s (%.0f instructions a voice block)\n", 100.0 * per_fn[f] / all, FUNCTIONS[f].name,
                           (double)per_fn[f] / (double)(play.blocks + first.blocks));
        }
    }
    printf("  stack: %u bytes at the deepest\n", STACK - 64 - low_stack);
}

int main(int argc, char** argv) {
    if (argc < 4) { printf("trinket_compare host|blackfin|scenario N BANKS\n"); return 2; }
    std::string mode = argv[1];
    int count = atoi(argv[2]);
    folder = argv[3];
    on_blackfin = mode != "host";
    if (on_blackfin) {
        FILE* f = fopen(IMAGE, "rb");
        if (!f || fread(mem + IMAGE_AT, 1, IMAGE_END - IMAGE_AT, f) == 0) { printf("no image\n"); return 2; }
        fclose(f);
        memcpy(start, mem, sizeof start);
        if (VOICE_BYTES * 8u > STACK - 0x10000u - VOICE0) { printf("voices too large\n"); return 2; }
    }
    if (mode == "scenario") { printf("scenario (the model, cycles a voice block):\n"); scenario(); }
    else lives(count);
    return 0;
}
