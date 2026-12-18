// TRINKET on the computer: a stand-in for the drum engine's surroundings (docs/drum-engine.md) around trinket_core.h,
// compiled exactly as the unit would compile the core. Nothing here proves anything about the OP-1 Field.
//
// The stand-in: eight voices; a note takes a free voice, else the one that began first (cut, as the unit's
// allocation would); the key let go after the note's length; one category's bank in memory (the loader is the
// unit's, trinket_load.h; here the bank files are read whole). The block is 128 frames at 88,200 a second, stereo.
//
// A score is text, one line each:
//   set <name>=<value> ...        category (CHIME..JUNK or 0-7), mode (locked|human), reverse, stretch (50-200), pitch,
//                                 damp, age, attack, dynamics, space, tempo (BPM; 0: none known), pan (0-32), gain (dB)
//   <time s> <key 0-23> <velocity 0-127> <length s>
//   # a comment

#ifndef TRINKET_HOST_H
#define TRINKET_HOST_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../trinket_core.h"

static std::string bank_folder;
static std::vector<short> bank_memory[TK_BANKS_MOST]; // the slot's banks (the loader's places on the unit)
static TkShare share;

static inline int category_of(const std::string& s) {
    for (int c = 0; c < TK_CATEGORIES; ++c)
        if (s == TK_CATEGORY_NAME[c]) return c;
    return std::atoi(s.c_str());
}

// Read a category's banks into the slot (counting the generation on first, as the loader does before it writes).
static inline bool load_category(TkShare* sh, int c) {
    if (sh->category == c && sh->bank[0]) return true;
    sh->gen += 1u;
    sh->category = -1;
    for (int b = 0; b < TK_BANKS_MOST; ++b) sh->bank[b] = 0;
    std::string lower = TK_CATEGORY_NAME[c];
    for (char& ch : lower) ch = (char)std::tolower(ch);
    for (unsigned b = 0; b < TK_CATEGORY[c].banks; ++b) {
        char name[64];
        std::snprintf(name, sizeof name, "/%s_b%u.raw", lower.c_str(), b);
        FILE* f = std::fopen((bank_folder + name).c_str(), "rb");
        if (!f) { std::fprintf(stderr, "no bank %s\n", name); return false; }
        std::fseek(f, 0, SEEK_END);
        long bytes = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        bank_memory[b].assign((size_t)bytes / 2, 0);
        size_t got = std::fread(bank_memory[b].data(), 1, (size_t)bytes, f);
        std::fclose(f);
        if ((long)got != bytes || (unsigned)bytes != 2u * TK_CATEGORY[c].bank_frames[b]) { std::fprintf(stderr, "bank size\n"); return false; }
        sh->bank[b] = bank_memory[b].data();
    }
    sh->category = c;
    return true;
}

struct Settings {
    int category = 0, mode = TK_LOCKED, reverse = 0, stretch = 100;
    int pitch = 50, damp = 0, age = 0, attack = 50, dynamics = 50, space = 0;
    double tempo = 90, gain_db = 0;
    int pan = TK_PAN_CENTRE;
};
struct Note { double t, len; int key, velocity; Settings s; };
struct Score { std::vector<Note> notes; double tail = 1.5; };

static inline bool set_value(Settings& s, const std::string& k, const std::string& v) {
    if (k == "category") s.category = category_of(v);
    else if (k == "mode") s.mode = v == "human" ? TK_HUMAN : v == "locked" ? TK_LOCKED : std::atoi(v.c_str());
    else if (k == "reverse") s.reverse = std::atoi(v.c_str());
    else if (k == "stretch") s.stretch = std::atoi(v.c_str());
    else if (k == "variation") {}                         // pack 4: no longer a setting (HUMAN's amount is fixed)
    else if (k == "pitch") s.pitch = std::atoi(v.c_str());
    else if (k == "damp") s.damp = std::atoi(v.c_str());
    else if (k == "age") s.age = std::atoi(v.c_str());
    else if (k == "attack") s.attack = std::atoi(v.c_str());
    else if (k == "dynamics") s.dynamics = std::atoi(v.c_str());
    else if (k == "space") s.space = std::atoi(v.c_str());
    else if (k == "tempo") s.tempo = std::atof(v.c_str());
    else if (k == "pan") s.pan = std::atoi(v.c_str());
    else if (k == "gain") s.gain_db = std::atof(v.c_str());
    else return false;
    return true;
}

static inline Score read_score(const char* path) {
    Score sc;
    FILE* f = std::fopen(path, "r");
    if (!f) { std::fprintf(stderr, "cannot read %s\n", path); std::exit(2); }
    char line[1024];
    Settings s;
    while (std::fgets(line, sizeof line, f)) {
        std::string l(line);
        if (l.empty() || l[0] == '#' || l[0] == '\n') continue;
        if (l.compare(0, 4, "set ") == 0 || l.compare(0, 5, "tail ") == 0) {
            if (l[0] == 't') { sc.tail = std::atof(l.c_str() + 5); continue; }
            size_t at = 4;
            while (at < l.size()) {
                size_t sp = l.find_first_of(" \t\n", at);
                std::string kv = l.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
                size_t eq = kv.find('=');
                if (eq != std::string::npos && !set_value(s, kv.substr(0, eq), kv.substr(eq + 1)))
                    std::fprintf(stderr, "unknown setting %s\n", kv.c_str());
                if (sp == std::string::npos) break;
                at = sp + 1;
            }
            continue;
        }
        Note n;
        if (std::sscanf(line, "%lf %d %d %lf", &n.t, &n.key, &n.velocity, &n.len) == 4) {
            n.s = s;
            sc.notes.push_back(n);
        }
    }
    std::fclose(f);
    std::stable_sort(sc.notes.begin(), sc.notes.end(), [](const Note& a, const Note& b) { return a.t < b.t; });
    return sc;
}

struct Slot { TkVoice* v = 0; bool on = false, released = false; long start = 0, release_at = 0; Settings s; };

static inline void heard_of(const Settings& s, int* h) {
    h[TK_PITCH] = s.pitch; h[TK_DAMP] = s.damp; h[TK_AGE] = s.age; h[TK_ATTACK] = s.attack;
    h[TK_DYNAMICS] = s.dynamics; h[TK_SPACE] = s.space;
}
static inline TkSet set_of(const Settings& s) { TkSet t; t.category = s.category; t.mode = s.mode; t.reverse = s.reverse; t.stretch = s.stretch; return t; }
static inline tk_u32 period_of(double bpm) {           // a 96th of a beat in 44.1 kHz frames x 2^18
    return bpm > 0 ? (tk_u32)std::llround(60.0 / bpm / 96.0 * 44100.0 * 262144.0) : 0u;
}

static std::vector<TkVoice> voice_memory;
static long blocks_rendered = 0;
static int most_voices = 0;

// Render a score: stereo, interleaved, at 88,200 (left, right), with each note's own gain applied after the voice.
static inline std::vector<double> render(const Score& sc) {
    voice_memory.assign(8, TkVoice());
    Slot slot[8];
    for (int i = 0; i < 8; ++i) { slot[i].v = &voice_memory[(size_t)i]; tk_reset(slot[i].v); }
    double end_s = 0;
    for (const Note& n : sc.notes) end_s = std::max(end_s, n.t + n.len);
    long frames = (long)((end_s + sc.tail) * 88200);
    frames = (frames + TK_FRAMES - 1) / TK_FRAMES * TK_FRAMES;
    std::vector<double> y((size_t)frames * 2, 0.0);
    size_t next = 0;
    int out[2 * TK_FRAMES];
    for (long b = 0; b * TK_FRAMES < frames; ++b) {
        long f0 = b * TK_FRAMES, f1 = f0 + TK_FRAMES;
        // notes beginning in this block begin at its start (the unit starts a note on a block)
        while (next < sc.notes.size() && (long)(sc.notes[next].t * 88200) < f1) {
            const Note& n = sc.notes[next++];
            if (!load_category(&share, n.s.category)) continue;
            int pick = -1;
            for (int i = 0; i < 8; ++i) if (!slot[i].on) { pick = i; break; }
            if (pick < 0) {                               // the one that began first
                pick = 0;
                for (int i = 1; i < 8; ++i) if (slot[i].start < slot[pick].start) pick = i;
            }
            Slot& s = slot[pick];
            int heard[TK_HEARD];
            heard_of(n.s, heard);
            TkSet set = set_of(n.s);
            tk_begin(s.v, &share, &set, heard, n.key, n.velocity, 1u << 27, period_of(n.s.tempo), n.s.pan);
            s.on = true;
            s.released = false;
            s.start = f0;
            s.release_at = (long)((n.t + n.len) * 88200);
            s.s = n.s;
        }
        int on = 0;
        for (int i = 0; i < 8; ++i) {
            Slot& s = slot[i];
            if (!s.on) continue;
            ++on;
            if (!s.released && f0 >= s.release_at) { tk_let_go(s.v); s.released = true; }
            int heard[TK_HEARD];
            heard_of(s.s, heard);
            int alive = tk_block(s.v, &share, heard, out);
            double g = std::pow(10.0, s.s.gain_db / 20) / 2147483648.0;
            for (int k = 0; k < TK_FRAMES; ++k) {
                y[(size_t)(f0 + k) * 2] += out[2 * k] * g;
                y[(size_t)(f0 + k) * 2 + 1] += out[2 * k + 1] * g;
            }
            ++blocks_rendered;
            if (!alive) s.on = false;
        }
        most_voices = std::max(most_voices, on);
    }
    return y;
}

// 88,200 to 44,100, each side: a half-band windowed sinc (REEL's).
static inline std::vector<double> decimate(const std::vector<double>& x) {
    const int T = 63;
    double h[T], sum = 0;
    for (int i = 0; i < T; ++i) {
        double n = i - (T - 1) / 2.0, sinc = n == 0 ? 0.5 : std::sin(M_PI * n / 2) / (M_PI * n);
        h[i] = sinc * (0.42 - 0.5 * std::cos(2 * M_PI * i / (T - 1)) + 0.08 * std::cos(4 * M_PI * i / (T - 1)));
        sum += h[i];
    }
    size_t frames = x.size() / 2;
    std::vector<double> y((frames / 2) * 2);
    for (size_t j = 0; j < frames / 2; ++j)
        for (int c = 0; c < 2; ++c) {
            double a = 0;
            for (int i = 0; i < T; ++i) {
                long at = (long)(2 * j) - i + (T - 1) / 2;
                if (at >= 0 && (size_t)at < frames) a += x[(size_t)at * 2 + (size_t)c] * h[i];
            }
            y[j * 2 + (size_t)c] = a / sum;
        }
    return y;
}

// 16-bit stereo WAV at `rate`.
static inline void write_wav(const char* path, const std::vector<double>& x, int rate = 44100) {
    FILE* f = std::fopen(path, "wb");
    if (!f) { std::fprintf(stderr, "cannot write %s\n", path); std::exit(2); }
    uint32_t n = (uint32_t)(x.size() / 2), bytes = n * 4, riff = 36 + bytes, r = (uint32_t)rate, br = r * 4, fmt = 16;
    uint16_t format = 1, channels = 2, align = 4, bits = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmt, 4, 1, f); std::fwrite(&format, 2, 1, f); std::fwrite(&channels, 2, 1, f);
    std::fwrite(&r, 4, 1, f); std::fwrite(&br, 4, 1, f); std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f);
    std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f);
    for (double v : x) {
        double s = std::floor(v * 32767.0 + 0.5);
        int16_t q = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
        std::fwrite(&q, 2, 1, f);
    }
    std::fclose(f);
}

// K-weighted level (BS.1770) of the two sides summed as power, n frames from `from`, of interleaved stereo.
static inline double k_level(const std::vector<double>& x, size_t from, size_t n, double rate) {
    double k = std::tan(M_PI * 1681.974450955533 / rate), q = 0.7071752369554196, g = std::pow(10, 3.999843853973347 / 20);
    double vb = std::pow(g, 0.4996667741545416), a0 = 1 + k / q + k * k;
    double b[3] = {(g + vb * k / q + k * k) / a0, 2 * (k * k - g) / a0, (g - vb * k / q + k * k) / a0};
    double a[3] = {1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0};
    double k2 = std::tan(M_PI * 38.13547087602444 / rate), q2 = 0.5003270373238773, a02 = 1 + k2 / q2 + k2 * k2;
    double c2[3] = {1, 2 * (k2 * k2 - 1) / a02, (1 - k2 / q2 + k2 * k2) / a02};
    double s = 0;
    size_t frames = x.size() / 2;
    for (int c = 0; c < 2; ++c) {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
        for (size_t i = 0; i < from + n && i < frames; ++i) {
            double v = x[i * 2 + (size_t)c], y = b[0] * v + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2;
            x2 = x1; x1 = v; y2 = y1; y1 = y;
            double z = y - 2 * u1 + u2 - c2[1] * z1 - c2[2] * z2;
            u2 = u1; u1 = y; z2 = z1; z1 = z;
            if (i >= from) s += z * z;
        }
    }
    return -0.691 + 10 * std::log10(s / (double)n + 1e-30);
}

static inline double peak_of(const std::vector<double>& x) {
    double p = 0;
    for (double v : x) p = std::max(p, std::fabs(v));
    return p;
}

#endif
