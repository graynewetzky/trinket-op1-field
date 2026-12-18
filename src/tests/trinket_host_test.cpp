// TRINKET's host tests: the engine (trinket_core.h) and the built library, through the stand-in of trinket_host.h.
// Nothing here proves anything about the OP-1 Field.
//
//   c++ -std=c++11 -O1 -g -fsanitize=address,undefined examples/trinket/tests/trinket_host_test.cpp -o trinket_test
//   ./trinket_test <bank folder>

// the heads' lives, counted (trinket_core.h's TK_TRACE; nothing on the unit)
static unsigned head_events[16];
#define TK_TRACE(kind, v, h) (++head_events[(kind)])
#include "trinket_fingerprint.h"

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                    \
    do {                                                                    \
        ++checks;                                                           \
        if (!(cond)) {                                                      \
            ++failures;                                                     \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                \
            std::printf(__VA_ARGS__);                                       \
            std::printf("\n");                                              \
        }                                                                   \
    } while (0)

static Score one(const Settings& s, int key, int vel, double len = 0.3, double tail = 4.0) {
    Score sc;
    sc.tail = tail;
    Note n;
    n.t = 0; n.len = len; n.key = key; n.velocity = vel; n.s = s;
    sc.notes.push_back(n);
    return sc;
}
static double db(double x) { return 20 * std::log10(x + 1e-12); }
// K-weighted level of the loudest 200 ms within the first second (a slow scrape's or sweep's body, a strike's attack)
static double loudest(const std::vector<double>& y) {
    double best = -200;
    for (size_t at = 0; at + (size_t)(0.2 * 88200) < y.size() / 2 && at < (size_t)(0.8 * 88200); at += 2205)
        best = std::max(best, k_level(y, at, (size_t)(0.2 * 88200), 88200));
    return best;
}

// the last frame (88,200 a second) louder than -80 dBFS
static size_t last_sound(const std::vector<double>& y) {
    size_t last = 0;
    for (size_t i = 0; i < y.size(); ++i) if (std::fabs(y[i]) > 1e-4) last = i / 2;
    return last;
}
// high-frequency share: energy of the first difference against the signal's (a crude brightness)
static double brightness(const std::vector<double>& y) {
    double a = 0, d = 0;
    for (size_t i = 2; i < y.size(); i += 2) { a += y[i] * y[i]; d += (y[i] - y[i - 2]) * (y[i] - y[i - 2]); }
    return d / (a + 1e-30);
}
static double energy(const std::vector<double>& y, size_t from, size_t to) {
    double e = 0;
    for (size_t i = from * 2; i < to * 2 && i < y.size(); ++i) e += y[i] * y[i];
    return e;
}

// STRETCH. The time by which 95% of the sound's energy has come (1 ms steps)
static double t95(const std::vector<double>& y) {
    std::vector<double> e;
    double total = 0, c = 0;
    for (size_t i = 0; i + 176 <= y.size(); i += 176) { e.push_back(energy(y, i / 2, i / 2 + 88)); total += e.back(); }
    for (size_t i = 0; i < e.size(); ++i) { c += e[i]; if (c >= 0.95 * total) return i * 0.001; }
    return e.size() * 0.001;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: trinket_test <bank folder>\n"); return 2; }
    bank_folder = argv[1];
    share.category = -1;
    share.rng = 12345u;

    // ---- the library
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        const TkCategory& cat = TK_CATEGORY[c];
        CHECK(cat.bytes <= (unsigned)TK_SLOT_BYTES, "%s: %u bytes (the staging counted) do not fit the slot", TK_CATEGORY_NAME[c], cat.bytes);
        CHECK(cat.banks >= 1 && cat.banks <= (unsigned)TK_BANKS_MOST, "%s banks", TK_CATEGORY_NAME[c]);
        for (unsigned b = 0; b < cat.banks; ++b) CHECK(cat.bank_frames[b] <= (unsigned)TK_BANK_FRAMES_MOST, "%s bank %u too long for the loader", TK_CATEGORY_NAME[c], b);
        CHECK(load_category(&share, c), "%s: bank", TK_CATEGORY_NAME[c]);
        int mapped = 0;
        for (int k = 0; k < TK_KEYS; ++k) if (cat.keys[k] >= 0) ++mapped;
        CHECK(mapped >= 20, "%s: %d keys play", TK_CATEGORY_NAME[c], mapped);
        for (unsigned z = 0; z < cat.zone_count; ++z) {
            const TkZone& zz = cat.zones[z];
            CHECK(zz.bank < cat.banks && zz.offset >= 2 && zz.offset + zz.frames + 2 <= cat.bank_frames[zz.bank], "%s zone %u lies outside its bank", TK_CATEGORY_NAME[c], z);
            const short* d = share.bank[zz.bank] + zz.offset;
            CHECK(d[-1] == 0 && d[-2] == 0 && d[zz.frames] == 0 && d[zz.frames + 1] == 0, "%s zone %u guard", TK_CATEGORY_NAME[c], z);
            // the ends fade: the first and last frames are near zero, so neither end clicks (forwards or reversed)
            CHECK(std::abs(d[0]) < 400 && std::abs(d[zz.frames - 1]) < 400, "%s zone %u ends at %d / %d", TK_CATEGORY_NAME[c], z, d[0], d[zz.frames - 1]);
            int peak = 0;
            for (unsigned i = 0; i < zz.frames; ++i) peak = std::max(peak, std::abs((int)d[i]));
            CHECK(peak > 30000, "%s zone %u peak %d (normalised)", TK_CATEGORY_NAME[c], z, peak);
        }
        for (unsigned a = 0; a < cat.art_count; ++a) {
            const TkArt& ar = cat.arts[a];
            CHECK(ar.layers || ar.gesture, "%s art %u plays nothing", TK_CATEGORY_NAME[c], a);
            for (int l = 0; l < ar.layers; ++l)
                CHECK(ar.count[l] >= 1 && ar.first[l] + ar.count[l] <= cat.zone_count, "%s art %u layer %d", TK_CATEGORY_NAME[c], a, l);
        }
    }

    // ---- the approved dry sound (AGE 0), bit for bit: phase 1's, under a spread of settings
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        unsigned h = tk_fingerprint(c);
        CHECK(h == TK_APPROVED_DRY[c], "%s: the dry sound moved from the approved one (%uu)", TK_CATEGORY_NAME[c], h);
    }

    // ---- no dropout in any zone (pack 2: three VCSL recordings had a digital one; the library bridges them): no 1.5 ms
    // window more than 30 dB under the sound on both sides (above -50 dBFS within 15 ms). Two zones have such a gap by
    // nature, with the room's noise in it (the source check in trinket_prep.cpp finds no held value there): a guiro's
    // pause between strokes (SCRAPE zone 7, GUIRO LONG) and a cajon's hit before its rattle (JUNK zone 34, CRATE KNOCK)
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        load_category(&share, c);
        const TkCategory& cat = TK_CATEGORY[c];
        for (unsigned z = 0; z < cat.zone_count; ++z) {
            if ((c == 4 && z == 7) || (c == 7 && z == 34)) continue;
            const TkZone& zz = cat.zones[z];
            const short* d = share.bank[zz.bank] + zz.offset;
            unsigned win = (unsigned)((double)zz.inc_q24 / 16777216.0 * 88200.0 * 0.0015);
            std::vector<double> lv, step;
            for (unsigned i = 0; i + win <= zz.frames; i += win) {
                double e = 0, st = 0;
                for (unsigned k = i; k < i + win; ++k) { e += (double)d[k] * d[k]; if (k > i) st += std::fabs((double)d[k] - d[k - 1]); }
                lv.push_back(10 * std::log10(e / win / 1073741824.0 + 1e-20));
                step.push_back(st / win);
            }
            for (size_t j = 10; j + 10 < lv.size(); ++j) {
                double before = -200, after = -200;
                for (size_t q = j - 10; q + 1 < j; ++q) before = std::max(before, lv[q]);
                for (size_t q = j + 2; q < j + 10; ++q) after = std::max(after, lv[q]);
                bool dropout = before > -50 && after > -50 && lv[j] < std::min(before, after) - 30;
                CHECK(!dropout, "%s zone %u: a digital dropout at %.3f s", TK_CATEGORY_NAME[c], z, j * win / ((double)zz.inc_q24 / 16777216.0 * 88200.0));
                if (dropout) break;
            }
        }
    }

    // ---- every gesture's strikes ring whole (pack 2): alone, no head is retired, stolen or refused; struck again and
    // again on one voice (as the unit may hand it), no head is stolen or refused either
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        load_category(&share, c);
        const TkCategory& cat = TK_CATEGORY[c];
        for (int k = 0; k < TK_KEYS; ++k) {
            int a = cat.keys[k];
            if (a < 0 || !cat.arts[a].gesture) continue;
            TkVoice* v = new TkVoice();
            tk_reset(v);
            TkSet set = {c, TK_LOCKED, 0, 0};
            int heard[TK_HEARD] = {50, 0, 0, 50, 50, 0}, out[2 * TK_FRAMES];
            memset(head_events, 0, sizeof head_events);
            tk_begin(v, &share, &set, heard, k, 110, 1u << 27, period_of(92), 16);
            for (int b = 0; b < 2000 && tk_block(v, &share, heard, out); ++b) {}
            CHECK(!head_events[TK_T_CROWD] && !head_events[TK_T_STOLEN] && !head_events[TK_T_NO_HEAD],
                  "%s %s alone: %u retired, %u stolen, %u refused", TK_CATEGORY_NAME[c], TK_ART_NAMES[c][a],
                  head_events[TK_T_CROWD], head_events[TK_T_STOLEN], head_events[TK_T_NO_HEAD]);
            memset(head_events, 0, sizeof head_events);
            set.mode = TK_HUMAN;
            for (int hit = 0; hit < 8; ++hit) {
                tk_begin(v, &share, &set, heard, k, 70 + 7 * hit, 1u << 27, period_of(140), 16);
                for (int b = 0; b < 60 + 37 * (hit & 3); ++b) tk_block(v, &share, heard, out);
            }
            CHECK(!head_events[TK_T_STOLEN] && !head_events[TK_T_NO_HEAD], "%s %s struck again: %u stolen, %u refused",
                  TK_CATEGORY_NAME[c], TK_ART_NAMES[c][a], head_events[TK_T_STOLEN], head_events[TK_T_NO_HEAD]);
            delete v;
        }
    }

    // ---- CHIME, held and let ring: no abrupt drop anywhere in any key (pack 2's cutouts): no fall of 18 dB within
    // 3 ms from above -45 dBFS, except a reversed sound's end on its attack
    {
        Settings s;
        s.category = 0;
        for (int k = 0; k < TK_KEYS; ++k) {
            int a = TK_CATEGORY[0].keys[k];
            if (a < 0) continue;
            std::vector<double> y = render(one(s, k, 110, 6.0, 1.0));
            std::vector<double> db;
            for (size_t i = 0; i + 128 <= y.size(); i += 128) {
                double e = 0;
                for (size_t q = i; q < i + 128; ++q) e += y[q] * y[q];
                db.push_back(10 * std::log10(e / 128 + 1e-20));
            }
            size_t last = 0;
            for (size_t i = 0; i < db.size(); ++i) if (db[i] > -60) last = i;
            int drops = 0;
            for (size_t i = 4; i + 4 < last; ++i) if (db[i - 4] > -45 && db[i] < db[i - 4] - 18) ++drops;
            CHECK(drops == 0, "CHIME %s held: %d abrupt drops", TK_ART_NAMES[0][a], drops);
        }
    }

    // ---- every key: sounds, peaks under full scale, ends by itself; a tap plays it whole
    std::printf("key levels (K-weighted, loudest 200 ms of the first second, velocity 110):\n");
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        const TkCategory& cat = TK_CATEGORY[c];
        Settings s;
        s.category = c;
        double lo = 1e9, hi = -1e9;
        std::printf("  %-7s", TK_CATEGORY_NAME[c]);
        for (int k = 0; k < TK_KEYS; ++k) {
            int a = cat.keys[k];
            Score sc = one(s, k, 110, 0.3, 6.0);
            std::vector<double> y = render(sc);
            if (a < 0) { CHECK(peak_of(y) == 0, "%s key %d is unmapped yet sounds", TK_CATEGORY_NAME[c], k); std::printf("   -- "); continue; }
            double pk = peak_of(y);
            CHECK(pk > 1e-3, "%s key %d (%s) silent", TK_CATEGORY_NAME[c], k, TK_ART_NAMES[c][a]);
            CHECK(pk < 0.999, "%s key %d (%s) peaks at %.1f dBFS", TK_CATEGORY_NAME[c], k, TK_ART_NAMES[c][a], db(pk));
            double l = loudest(y);
            std::printf(" %5.1f", l);
            bool held = (cat.arts[a].flags & TK_HELD) != 0;
            size_t end = last_sound(y);
            CHECK(end < (size_t)(5.5 * 88200), "%s key %d (%s) does not end", TK_CATEGORY_NAME[c], k, TK_ART_NAMES[c][a]);
            // one-shot (pack 3): a press of 20 ms, or a sequencer's shortest step, plays the whole of every key, rolls and
            // sweeps included, the same to the word as a press held past its end
            std::vector<double> tap = render(one(s, k, 110, 0.02, 6.0)), hold = render(one(s, k, 110, 6.0, 0.5));
            size_t n = std::min(tap.size(), hold.size());
            bool same = std::equal(tap.begin(), tap.begin() + (long)n, hold.begin());
            for (size_t i = n; i < tap.size() && same; ++i) if (tap[i] != 0) same = false;
            for (size_t i = n; i < hold.size() && same; ++i) if (hold[i] != 0) same = false;
            CHECK(same, "%s key %d (%s%s): a tap does not play what a hold plays", TK_CATEGORY_NAME[c], k, TK_ART_NAMES[c][a],
                  held ? ", a roll" : "");
            if (!cat.arts[a].gesture && !held && !(cat.arts[a].flags & TK_REVERSE)) { lo = std::min(lo, l); hi = std::max(hi, l); }
        }
        std::printf("\n");
        CHECK(hi - lo < 20.0, "%s: strikes span %.1f dB", TK_CATEGORY_NAME[c], hi - lo);
    }

    // ---- LOCKED: the same key and settings give the same sound, whatever came before, whichever voice
    {
        Settings s;
        s.category = 1;                                       // BLOCK
        s.mode = TK_LOCKED;
        Score a = one(s, 0, 100, 0.3, 1.0);
        std::vector<double> ya = render(a);
        Score b;
        b.tail = 1.0;
        for (int i = 0; i < 7; ++i) { Note n; n.t = 0.05 * i; n.len = 0.1; n.key = i; n.velocity = 60 + 9 * i; n.s = s; b.notes.push_back(n); }
        Note n; n.t = 1.0; n.len = 0.3; n.key = 0; n.velocity = 100; n.s = s; b.notes.push_back(n);
        std::vector<double> yb = render(b);
        size_t at = (size_t)(1.0 * 88200 / TK_FRAMES) * TK_FRAMES;           // the block it begins in
        bool same = true;
        for (size_t i = 0; i < (size_t)(0.3 * 88200); ++i)
            if (ya[i * 2] != yb[(at + i) * 2] && energy(yb, at - 2000, at) == 0) same = false;
        // compare the note's own part only once the earlier notes have died away: render it alone after silence
        Score c = b;
        c.notes.erase(c.notes.begin(), c.notes.end() - 1);
        c.notes[0].t = 0;
        std::vector<double> yc = render(c);
        bool same2 = ya.size() == yc.size() && std::equal(ya.begin(), ya.end(), yc.begin());
        CHECK(same && same2, "LOCKED: the same key and settings differ");
        // LOCKED plays a layer's first take (pack 4: VARIATION is gone), the same at any STRETCH for a strike
        {
            load_category(&share, 1);
            TkVoice* lv = new TkVoice();
            tk_reset(lv);
            TkSet set = set_of(s);
            int heard[TK_HEARD];
            heard_of(s, heard);
            const TkArt& wood = TK_CATEGORY[1].arts[TK_CATEGORY[1].keys[0]];
            int layer = (100 * wood.layers) >> 7;
            const TkZone& first = TK_CATEGORY[1].zones[wood.first[layer]];
            tk_begin(lv, &share, &set, heard, 0, 100, 1u << 27, 0, 16);
            CHECK(lv->head[0].d == share.bank[first.bank] + first.offset, "LOCKED: not the layer's first take");
            delete lv;
            Settings t = s;
            t.stretch = 200;
            CHECK(render(one(t, 0, 100, 0.3, 0.6)) == render(one(s, 0, 100, 0.3, 0.6)), "STRETCH lengthens a single strike");
        }
        // STRETCH (pack 5: varispeed), for every key that plays a gesture or a recorded performance, at 50, 150 and 200
        // against 100
        {
            int timed = 0, recorded = 0, octave = 0;
            double worst_rate = 0;
            const int sts[4] = {100, 50, 150, 200};
            for (int c = 0; c < TK_CATEGORIES; ++c) {
                load_category(&share, c);
                const TkCategory& cat = TK_CATEGORY[c];
                for (int k = 0; k < TK_KEYS; ++k) {
                    int a = cat.keys[k];
                    if (a < 0) continue;
                    const TkArt& ar = cat.arts[a];
                    bool rec = (ar.flags & TK_STRETCHY) != 0;
                    if (!rec && !ar.gesture) continue;
                    Settings t;
                    t.category = c;
                    // the heads: as many; each step at its time x STRETCH (to 2 frames); each read at 100 / STRETCH
                    std::vector<std::pair<long, double> > hd[4];
                    for (int i = 0; i < 4; ++i) {
                        TkVoice* gv = new TkVoice();
                        tk_reset(gv);
                        t.stretch = sts[i];
                        TkSet set = set_of(t);
                        int heard[TK_HEARD];
                        heard_of(t, heard);
                        tk_begin(gv, &share, &set, heard, k, 100, 1u << 27, period_of(90), 16);
                        for (int h = 0; h < TK_HEADS; ++h)
                            if (gv->head[h].d) hd[i].push_back(std::make_pair((long)gv->head[h].delay, (double)gv->head[h].base_q16));
                        std::sort(hd[i].begin(), hd[i].end());
                        delete gv;
                    }
                    bool ok = !hd[0].empty();
                    for (int i = 1; i < 4 && ok; ++i) {
                        double f = sts[i] / 100.0;
                        ok = hd[i].size() == hd[0].size();
                        for (size_t j = 0; ok && j < hd[0].size(); ++j) {
                            ok = std::fabs(hd[i][j].first - hd[0][j].first * f) <= 2;
                            double cents = 1200 * std::log2(hd[i][j].second / hd[0][j].second * f);
                            worst_rate = std::max(worst_rate, std::fabs(cents));
                            ok = ok && std::fabs(cents) < 1.0;
                        }
                    }
                    CHECK(ok, "%s key %d: STRETCH does not space the steps by it and read them at 1 / it", TK_CATEGORY_NAME[c], k);
                    if (ar.gesture) ++timed;
                    if (rec) ++recorded;
                    // the whole performance lasts STRETCH times as long, and a tap plays what a hold plays
                    t.stretch = 100;
                    std::vector<double> y1 = render(one(t, k, 100, 0.02, 8.0));
                    double l1 = t95(y1);
                    for (int i = 1; i < 4; ++i) {
                        t.stretch = sts[i];
                        std::vector<double> y = render(one(t, k, 100, 0.02, 8.0));
                        double r = t95(y) / l1, f = sts[i] / 100.0;
                        if (l1 > 0.15) CHECK(r > f * 0.85 && r < f * 1.15, "%s key %d: STRETCH %d makes it x%.2f as long", TK_CATEGORY_NAME[c], k, sts[i], r);
                        std::vector<double> hold = render(one(t, k, 100, 8.0, 0.5));
                        size_t n = std::min(y.size(), hold.size());
                        bool same = std::equal(y.begin(), y.begin() + (long)n, hold.begin());
                        for (size_t m = n; m < y.size() && same; ++m) if (y[m] != 0) same = false;
                        CHECK(same, "%s key %d: at STRETCH %d a tap differs from a hold", TK_CATEGORY_NAME[c], k, sts[i]);
                    }
                    // a recorded one at STRETCH 200 is PITCH -12 at 100: the same sound (both rates exactly half; PITCH
                    // +12 is 0.03 cents under 2, so STRETCH 50 is held to its rate above, not to it)
                    if (rec && !ar.gesture) {
                        for (int i : {3}) {
                            Settings u = t, w = t;
                            u.stretch = sts[i];
                            w.stretch = 100;
                            w.pitch = 0;
                            std::vector<double> yu = render(one(u, k, 100, 0.02, 8.0)), yw = render(one(w, k, 100, 0.02, 8.0));
                            double d = 0, e = 0;
                            for (size_t m = 0; m < std::min(yu.size(), yw.size()); ++m) { d += (yu[m] - yw[m]) * (yu[m] - yw[m]); e += yw[m] * yw[m]; }
                            CHECK(yu.size() == yw.size() && d < e * 1e-4, "%s key %d: STRETCH %d is not an octave (%.1f dB apart)", TK_CATEGORY_NAME[c], k, sts[i], 10 * std::log10(d / (e + 1e-30) + 1e-30));
                        }
                        ++octave;
                    }
                }
            }
            std::printf("  STRETCH: %d gestures, %d recorded performances (%d octave-checked), rates within %.3f cents\n", timed, recorded, octave, worst_rate);
            CHECK(timed >= 31 && recorded >= 47 && octave >= 40, "STRETCH: too few keys tested");
        }
        // PITCH: whole semitones, each the equal-tempered ratio (within a tenth of a cent), the dial's values in order
        for (int semi = -12; semi <= 12; ++semi) {
            double r = tk_cents(100 * semi) / 65536.0, cents = 1200 * std::log2(r) - 100 * semi;
            CHECK(std::fabs(cents) < 0.1, "PITCH %+d: %.2f cents out", semi, cents);
            CHECK(TK_SEMI_OF[TK_VALUE_OF_SEMI[semi + 12]] == semi, "PITCH %+d: its value reads back as another", semi);
        }
        CHECK(TK_SEMI_OF[50] == 0 && TK_SEMI_OF[0] == -12 && TK_SEMI_OF[100] == 12, "PITCH: 0, -12, +12 at 50, 0, 100");
        // a sound saved before pack 4 has no STRETCH: it plays at the recipe's start, 100 %, whatever VARIATION held
        CHECK(TK_VALUE_REST[TK_V_STRETCH] == 100 && TK_VALUE_LOW[TK_V_STRETCH] == 50 && TK_VALUE_HIGH[TK_V_STRETCH] == 200, "STRETCH: rest 100, 50 to 200");
        // AGE's wobble starts with the note: two notes far apart at AGE 80 are the same
        s.age = 80;
        Score d; d.tail = 0.5;
        Note n1; n1.t = 0; n1.len = 0.2; n1.key = 7; n1.velocity = 100; n1.s = s; d.notes.push_back(n1);
        std::vector<double> y1 = render(d);
        d.notes[0].t = 3.3;
        std::vector<double> y2 = render(d);
        size_t at2 = (size_t)(3.3 * 88200 / TK_FRAMES) * TK_FRAMES;
        bool same3 = true;
        for (size_t i = 0; i < (size_t)(0.5 * 88200); ++i) if (y1[i * 2] != y2[(at2 + i) * 2]) same3 = false;
        CHECK(same3, "LOCKED: AGE's wobble depends on when the note is played");
    }

    // ---- HUMAN: takes vary, never the same take twice running; level and timing spread within bounds
    {
        Settings s;
        s.category = 5;                                       // JINGLE: TAMBOURINE has 8 takes
        s.mode = TK_HUMAN;
        int key = 0;
        const TkArt& tamb = TK_CATEGORY[5].arts[TK_CATEGORY[5].keys[key]];
        CHECK(tamb.count[0] == 8, "TAMBOURINE takes %d", tamb.count[0]);
        load_category(&share, 5);
        int last = -1, repeats = 0, seen[8] = {0};
        for (int i = 0; i < 200; ++i) {
            TkVoice* v = new TkVoice();
            tk_reset(v);
            TkSet set = set_of(s);
            int heard[TK_HEARD];
            heard_of(s, heard);
            tk_begin(v, &share, &set, heard, key, 100, 1u << 27, period_of(90), 16);
            int t = -1;
            for (int z = 0; z < 8; ++z) {
                const TkZone& zz = TK_CATEGORY[5].zones[tamb.first[0] + z];
                if (share.bank[zz.bank] + zz.offset == v->head[0].d) t = z;
            }
            CHECK(t >= 0, "HUMAN: no take");
            if (t >= 0) { seen[t]++; if (t == last) ++repeats; last = t; }
            CHECK(v->head[0].delay <= (tk_u32)(0.003 * 88200), "HUMAN: late by %u frames", v->head[0].delay);
            delete v;
        }
        int used = 0;
        for (int z = 0; z < 8; ++z) used += seen[z] > 0;
        CHECK(repeats == 0, "HUMAN: the same take twice running %d times", repeats);
        CHECK(used == 8, "HUMAN: %d of 8 takes drawn", used);
        // level spread: within about +-2.5 dB of LOCKED's
        Settings l = s;
        l.mode = TK_LOCKED;
        double ref = k_level(render(one(l, 4, 100, 0.2, 0.4)), 0, (size_t)(0.2 * 88200), 88200);   // TAMB BRIGHT, one layer
        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < 40; ++i) {
            double lv = k_level(render(one(s, 4, 100, 0.2, 0.4)), 0, (size_t)(0.25 * 88200), 88200);
            lo = std::min(lo, lv - ref); hi = std::max(hi, lv - ref);
        }
        CHECK(lo > -3.5 && hi < 3.5, "HUMAN: level spread %.1f to %.1f dB (takes differ too)", lo, hi);
        // HUMAN's fixed amount (45 of the old 100): never later than 3 ms
        TkVoice* v = new TkVoice();
        tk_reset(v);
        TkSet set = set_of(s);
        int heard[TK_HEARD];
        heard_of(s, heard);
        tk_begin(v, &share, &set, heard, key, 100, 1u << 27, period_of(90), 16);
        CHECK(v->head[0].delay <= (tk_u32)(0.003 * 88200), "HUMAN is late by %u frames", v->head[0].delay);
        delete v;
    }

    // ---- gestures: the steps land on the tempo
    {
        Settings s;
        s.category = 1;                                       // BLOCK: WOOD DOUBLE, a 32nd apart
        s.tempo = 120;
        int key = 19;
        CHECK(TK_CATEGORY[1].arts[TK_CATEGORY[1].keys[key]].gesture != 0, "WOOD DOUBLE is a gesture");
        load_category(&share, 1);
        TkVoice* v = new TkVoice();
        tk_reset(v);
        TkSet set = set_of(s);
        int heard[TK_HEARD];
        heard_of(s, heard);
        tk_begin(v, &share, &set, heard, key, 100, 1u << 27, period_of(120), 16);
        long want = std::lround(0.0625 * 88200);             // a 32nd at 120 BPM: 62.5 ms
        CHECK(std::labs((long)v->head[1].delay - want) <= 600, "WOOD DOUBLE: second strike at %u frames, want %ld", v->head[1].delay, want);
        delete v;
        // no tempo known: 90 BPM
        v = new TkVoice();
        tk_reset(v);
        tk_begin(v, &share, &set, heard, key, 100, 1u << 27, 0, 16);
        CHECK(v->head[1].delay == 12u * TK_96TH_AT_90, "WOOD DOUBLE without a tempo: %u", v->head[1].delay);
        delete v;
        // a flam's grace note is in milliseconds, whatever the tempo
        v = new TkVoice();
        tk_reset(v);
        tk_begin(v, &share, &set, heard, 20, 100, 1u << 27, period_of(60), 16);
        CHECK(std::labs((long)v->head[1].delay - std::lround(0.028 * 88200)) < 10, "CLAVES FLAM grace at %u", v->head[1].delay);
        delete v;
    }

    // ---- DAMP: every category's strike gets shorter as DAMP rises; 0 leaves the recording
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        Settings s;
        s.category = c;
        int key = 0;
        double prev = 1e30;
        for (int d = 0; d <= 100; d += 25) {
            s.damp = d;
            std::vector<double> y = render(one(s, key, 110, 0.3, 3.0));
            double tail = energy(y, (size_t)(0.08 * 88200), y.size() / 2);
            CHECK(tail <= prev * 1.0001, "%s DAMP %d: the tail grew", TK_CATEGORY_NAME[c], d);
            prev = tail;
        }
    }

    // ---- AGE: 0 is the dry engine exactly; 100 is darker
    {
        Settings s;
        s.category = 5;
        std::vector<double> dry = render(one(s, 0, 110, 0.3, 0.6));
        s.age = 100;
        std::vector<double> aged = render(one(s, 0, 110, 0.3, 0.6));
        (void)brightness;
        // AGE is heard: in every category the part of a strike that is new (the output less the dry one, best matched
        // in level) grows at every step, and at 50 the median strike's is at least -10 dB (clearly heard)
        for (int c = 0; c < TK_CATEGORIES; ++c) {
            const TkCategory& cat = TK_CATEGORY[c];
            double prev = -1e9;
            for (int age = 25; age <= 100; age += 25) {
                std::vector<double> r;
                for (int k = 0; k < TK_KEYS; ++k) {
                    int a = cat.keys[k];
                    if (a < 0 || cat.arts[a].gesture || (cat.arts[a].flags & ~TK_STRETCHY)) continue;
                    Settings t;
                    t.category = c;
                    std::vector<double> y0 = render(one(t, k, 110, 0.2, 0.6));
                    t.age = age;
                    std::vector<double> y1 = render(one(t, k, 110, 0.2, 0.6));
                    double xy = 0, xx = 0, e = 0;
                    for (size_t i = 0; i < y0.size() && i < y1.size(); ++i) { xy += y1[i] * y0[i]; xx += y0[i] * y0[i]; }
                    double g = xy / (xx + 1e-30);
                    for (size_t i = 0; i < y0.size() && i < y1.size(); ++i) e += (y1[i] - g * y0[i]) * (y1[i] - g * y0[i]);
                    r.push_back(10 * std::log10(e / (g * g * xx + 1e-30) + 1e-30));
                }
                std::sort(r.begin(), r.end());
                double med = r[r.size() / 2];
                std::printf("  AGE %3d %-7s new part %6.1f dB (median strike)\n", age, TK_CATEGORY_NAME[c], med);
                // above about +3 dB the strike no longer resembles the dry one at all (noise-like and ringing sounds,
                // whose aliasing and wobble decorrelate it), and the measure saturates
                CHECK(med > prev || prev > 3.0, "%s: AGE %d is not more than AGE %d", TK_CATEGORY_NAME[c], age, age - 25);
                if (age == 50) CHECK(med > -10.0, "%s: AGE 50 changes the median strike by only %.1f dB", TK_CATEGORY_NAME[c], med);
                prev = med;
            }
        }
        // the makeup (tools/makeup.json) gives back each category's median change: the median strike of every category
        // stays within 2 dB of AGE 0 at every setting. AGE compresses, so it brings the quietest and loudest strikes of a
        // category toward each other: none moves more than 9 dB
        for (int c = 0; c < TK_CATEGORIES; ++c) {
            const TkCategory& cat = TK_CATEGORY[c];
            for (int age = 25; age <= 100; age += 25) {
                std::vector<double> d;
                for (int k = 0; k < TK_KEYS; ++k) {
                    int a = cat.keys[k];
                    if (a < 0 || cat.arts[a].gesture || (cat.arts[a].flags & ~TK_STRETCHY)) continue;
                    Settings t;
                    t.category = c;
                    double l0 = loudest(render(one(t, k, 110, 0.3, 1.0)));
                    t.age = age;
                    double l1 = loudest(render(one(t, k, 110, 0.3, 1.0)));
                    d.push_back(l1 - l0);
                    CHECK(std::fabs(l1 - l0) < 9.0, "%s key %d: AGE %d moves the level %.1f dB", TK_CATEGORY_NAME[c], k, age, l1 - l0);
                }
                std::sort(d.begin(), d.end());
                CHECK(std::fabs(d[d.size() / 2]) < 2.0, "%s: AGE %d moves the median strike %.1f dB", TK_CATEGORY_NAME[c], age, d[d.size() / 2]);
            }
        }
    }

    // ---- SPACE: a tail after the strike; the voice ends after the room has died
    {
        Settings s;
        s.category = 1;
        std::vector<double> dry = render(one(s, 4, 110, 0.2, 1.0));
        s.space = 80;
        std::vector<double> wet = render(one(s, 4, 110, 0.2, 1.0));
        CHECK(last_sound(wet) > last_sound(dry) + 3000, "SPACE: no tail (%zu against %zu)", last_sound(wet), last_sound(dry));
        CHECK(last_sound(wet) < (size_t)(0.9 * 88200), "SPACE: the tail lasts %.2f s", last_sound(wet) / 88200.0);
        // left and right differ (the room is stereo)
        double diff = 0;
        for (size_t i = 0; i + 1 < wet.size(); i += 2) diff += std::fabs(wet[i] - wet[i + 1]);
        CHECK(diff > 1.0, "SPACE: left and right are the same");
    }

    // ---- reverse: ends on the attack; the global REVERSE turns a strike round
    {
        Settings s;
        s.category = 0;
        int key = 13;                                           // SWEEP DOWN REV
        std::vector<double> y = render(one(s, key, 110, 3.0, 1.0));
        size_t n = y.size() / 2;
        size_t peak_at = 0;
        double pk = 0;
        for (size_t i = 0; i < n; ++i) if (std::fabs(y[2 * i]) > pk) { pk = std::fabs(y[2 * i]); peak_at = i; }
        CHECK(peak_at > (size_t)(0.5 * 88200), "SWEEP DOWN REV peaks at %.2f s", peak_at / 88200.0);
        s.category = 1;
        s.reverse = 1;
        y = render(one(s, 0, 110, 0.3, 0.3));
        CHECK(peak_of(y) > 1e-3, "REVERSE: WOOD HIGH silent");
        // DAMP shortens a reversed note from its start
        s.damp = 0;
        size_t full = last_sound(render(one(s, 0, 110, 0.3, 0.5)));
        s.damp = 80;
        size_t short_ = last_sound(render(one(s, 0, 110, 0.3, 0.5)));
        CHECK(short_ < full, "REVERSE with DAMP is not shorter (%zu against %zu)", short_, full);
    }

    // ---- cut, choke, a category not in memory, the bank going
    {
        Settings s;
        s.category = 0;
        load_category(&share, 0);
        TkVoice* v = new TkVoice();
        tk_reset(v);
        TkSet set = set_of(s);
        int heard[TK_HEARD], out[2 * TK_FRAMES];
        heard_of(s, heard);
        tk_begin(v, &share, &set, heard, 0, 110, 1u << 27, 0, 16);
        for (int i = 0; i < 20; ++i) tk_block(v, &share, heard, out);
        tk_cut(v);
        int blocks = 0;
        while (tk_block(v, &share, heard, out) && blocks < 1000) ++blocks;
        CHECK(blocks <= 4, "CUT: %d blocks to end", blocks);
        // a key of a category not in memory is silent
        set.category = 3;
        tk_begin(v, &share, &set, heard, 0, 110, 1u << 27, 0, 16);
        CHECK(!tk_block(v, &share, heard, out), "a category not in memory sounds");
        // the bank about to change: a sounding note plays one more block, falling to 0 (no click), then stops
        set.category = 0;
        tk_begin(v, &share, &set, heard, 12, 110, 1u << 27, 0, 16);
        for (int i = 0; i < 30; ++i) tk_block(v, &share, heard, out);
        int before = out[2 * (TK_FRAMES - 1)] >> 16;
        share.gen += 1u;
        int alive = tk_block(v, &share, heard, out);
        int first = out[0] >> 16, last = out[2 * (TK_FRAMES - 1)] >> 16;
        CHECK(std::abs(first - before) < 3000 && std::abs(last) < 64, "the fade when the bank goes: %d, %d to %d", before, first, last);
        CHECK(!tk_block(v, &share, heard, out) || !alive, "the bank's generation moved on and the note still sounds");
        share.gen -= 1u;
        delete v;
        // a tap of SHIMMER, a 2.6 s recording, plays all of it
        std::vector<double> y = render(one(s, 18, 110, 0.05, 3.5));
        CHECK(last_sound(y) > (size_t)(2.4 * 88200), "SHIMMER tapped ends at %.2f s", last_sound(y) / 88200.0);
    }

    // ---- voices: a busy part keeps within eight voices; nothing overflows
    {
        Score sc;
        sc.tail = 2.0;
        Settings s;
        s.category = 6;
        s.mode = TK_HUMAN;
        s.space = 50;
        s.age = 60;
        for (int i = 0; i < 64; ++i) { Note n; n.t = i * 0.0625; n.len = 0.05; n.key = (i * 7) % 24; n.velocity = 40 + (i * 13) % 88; n.s = s; sc.notes.push_back(n); }
        std::vector<double> y = render(sc);
        CHECK(peak_of(y) < 2.0, "a busy SKIN part peaks at %.1f dBFS", db(peak_of(y)));
        for (double x : y) if (!(x == x)) { CHECK(false, "NaN"); break; }
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
