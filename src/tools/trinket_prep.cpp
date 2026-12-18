// TRINKET's sample preparation, for the computer (not the unit). The reading, resampling, loudness and filter parts
// come from REEL's reel_bank (itself from RELIC's relic_bank). One recording at a time:
//
//   trinket_prep analyze <in.wav> [<in.wav> ...]
//       one JSON line per recording: frames, onset, peak, short-term K-weighted loudness, the floor, how long it
//       sounds (to 54 dB under its peak or 6 dB over its floor) and how alike its two microphones are.
//   trinket_prep build <in.wav> <out.raw> key=value ...
//       the prepared recording as 16-bit mono PCM: the two microphones summed (lined up), a digital dropout of the
//       recorder's bridged (repair_dropouts: three of VCSL's recordings have one), DC and rumble removed
//       (`hp` Hz), started `pre_ms` before its onset (a 0.5 ms fade in), ended where it falls `tail_db` under its
//       peak (or at `most` s) with an equal-power fade of `fade_ms`, optionally a region (`from`, `len` s) or turned
//       round (`reverse`=1: the decay first, ending on the attack), then made the bank's `rate` and peak-normalised
//       to -0.5 dBFS. The level it had before normalising is printed, so the engine's level can restore it.
//
// tools/trinket_library.py calls it; the recordings stay outside the repository. C++11, no libraries.
//
// c++ -std=c++11 -O2 examples/trinket/tools/trinket_prep.cpp -o trinket_prep


#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef std::vector<double> Vec;
static double RATE = 44100.0;          // 44.1 kHz while reading and taping; the bank's rate from then on

static void fail(const char* what) {
    std::fflush(stdout);
    std::fprintf(stderr, "trinket_prep: %s\n", what);
    std::exit(1);
}
// Any rate to 44.1 kHz: a Blackman-windowed sinc of 64 taps a side, cut at 0.95 of the lower Nyquist.
static Vec resample(const Vec& x, int rate) {
    double ratio = (double)rate / RATE, fc = 0.95 * std::min(1.0, RATE / (double)rate);
    size_t n = (size_t)((double)x.size() / ratio);
    Vec y(n);
    const int T = 64;
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i * ratio, s = 0;
        long c = (long)std::floor(t);
        for (long k = c - T + 1; k <= c + T; ++k) {
            if (k < 0 || (size_t)k >= x.size()) continue;
            double d = t - (double)k, w = 0.42 + 0.5 * std::cos(M_PI * d / T) + 0.08 * std::cos(2 * M_PI * d / T);
            double a = M_PI * fc * d;
            s += x[(size_t)k] * fc * (d == 0 ? 1.0 : std::sin(a) / a) * w;
        }
        y[i] = s;
    }
    return y;
}

// 16- or 24-bit PCM or 32-bit float, mono or stereo, any rate (made 44.1 kHz).
static void read_wav(const char* path, Vec& left, Vec& right) {
    FILE* f = std::fopen(path, "rb");
    if (!f) fail("cannot open the recording");
    std::vector<unsigned char> raw;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) raw.insert(raw.end(), buf, buf + n);
    std::fclose(f);
    if (raw.size() < 12 || std::memcmp(&raw[0], "RIFF", 4) || std::memcmp(&raw[8], "WAVE", 4)) fail("not a WAV file");
    size_t at = 12;
    int format = 0, channels = 0, rate = 0, bits = 0;
    const unsigned char* data = 0;
    size_t bytes = 0;
    while (at + 8 <= raw.size()) {
        uint32_t size = raw[at + 4] | raw[at + 5] << 8 | raw[at + 6] << 16 | (uint32_t)raw[at + 7] << 24;
        if (!std::memcmp(&raw[at], "fmt ", 4)) {
            format = raw[at + 8] | raw[at + 9] << 8;
            channels = raw[at + 10] | raw[at + 11] << 8;
            rate = raw[at + 12] | raw[at + 13] << 8 | raw[at + 14] << 16;
            bits = raw[at + 22] | raw[at + 23] << 8;
        } else if (!std::memcmp(&raw[at], "data", 4)) {
            data = &raw[at + 8];
            bytes = size;
            if (at + 8 + bytes > raw.size()) bytes = raw.size() - at - 8;
        }
        at += 8 + size + (size & 1);
    }
    if (!data || rate < 8000 || (channels != 1 && channels != 2)) fail("expected a mono or stereo WAV");
    int width = bits / 8;
    if (format == 0xFFFE) format = (bits == 32) ? 3 : 1;
    if (!((format == 1 && (bits == 16 || bits == 24)) || (format == 3 && bits == 32))) fail("unsupported sample format");
    size_t frames = bytes / (size_t)(width * channels);
    left.resize(frames);
    right.resize(frames);
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c) {
            const unsigned char* p = data + (i * channels + c) * width;
            double v;
            if (format == 3) {
                float x;
                std::memcpy(&x, p, 4);
                v = x;
            } else if (bits == 16) v = (int16_t)(p[0] | p[1] << 8) / 32768.0;
            else v = ((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) / 8388608.0;
            (c == 0 ? left : right)[i] = v;
            if (channels == 1) right[i] = v;
        }
    if (rate != 44100) {
        left = resample(left, rate);
        right = resample(right, rate);
    }
}

static size_t onset_of(const Vec& x) {
    double peak = 0;
    for (double v : x) peak = std::max(peak, std::fabs(v));
    for (size_t i = 0; i < x.size(); ++i)
        if (std::fabs(x[i]) > peak * 0.02) return i;
    return 0;
}
// K-weighted loudness (ITU-R BS.1770's two filters) of `n` frames from `from`, in dB.
static double k_loudness(const Vec& x, size_t from, size_t n) {
    double k = std::tan(M_PI * 1681.974450955533 / RATE), q = 0.7071752369554196, g = std::pow(10, 3.999843853973347 / 20);
    double vb = std::pow(g, 0.4996667741545416), a0 = 1 + k / q + k * k;
    double b[3] = {(g + vb * k / q + k * k) / a0, 2 * (k * k - g) / a0, (g - vb * k / q + k * k) / a0};
    double a[3] = {1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0};
    double k2 = std::tan(M_PI * 38.13547087602444 / RATE), q2 = 0.5003270373238773, a02 = 1 + k2 / q2 + k2 * k2;
    double b2[3] = {1, -2, 1}, c2[3] = {1, 2 * (k2 * k2 - 1) / a02, (1 - k2 / q2 + k2 * k2) / a02};
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0, s = 0;
    size_t count = 0;
    for (size_t i = from; i < from + n && i < x.size(); ++i) {
        double v = x[i];
        double y = b[0] * v + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2;
        x2 = x1; x1 = v; y2 = y1; y1 = y;
        double z = b2[0] * y + b2[1] * u1 + b2[2] * u2 - c2[1] * z1 - c2[2] * z2;
        u2 = u1; u1 = y; z2 = z1; z1 = z;
        s += z * z;
        ++count;
    }
    return 10 * std::log10(s / (double)(count ? count : 1) + 1e-20);
}

// ---------------------------------------------------------------- filters (RBJ biquads, any rate)

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double run(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
static Biquad bq(double b0, double b1, double b2, double a0, double a1, double a2) {
    Biquad b;
    b.b0 = b0 / a0; b.b1 = b1 / a0; b.b2 = b2 / a0; b.a1 = a1 / a0; b.a2 = a2 / a0;
    return b;
}
static Biquad high_pass(double hz, double q) {
    double w = 2 * M_PI * hz / RATE, al = std::sin(w) / (2 * q), c = std::cos(w);
    return bq((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
// Any ratio by a windowed sinc: `ratio` source frames a frame (2 plays an octave up). Cut below both Nyquists.
static Vec resample_ratio(const Vec& x, double ratio) {
    double fc = 0.95 * std::min(1.0, 1.0 / ratio);
    size_t n = (size_t)((double)x.size() / ratio);
    Vec y(n);
    const int T = 48;
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i * ratio, s = 0;
        long c = (long)std::floor(t);
        for (long k = c - T + 1; k <= c + T; ++k) {
            if (k < 0 || (size_t)k >= x.size()) continue;
            double d = t - (double)k, w = 0.42 + 0.5 * std::cos(M_PI * d / T) + 0.08 * std::cos(2 * M_PI * d / T);
            double a = M_PI * fc * d;
            s += x[(size_t)k] * fc * (d == 0 ? 1.0 : std::sin(a) / a) * w;
        }
        y[i] = s;
    }
    return y;
}


// ---------------------------------------------------------------- TRINKET's own

static double peak_of(const Vec& x) {
    double p = 0;
    for (double v : x) p = std::max(p, std::fabs(v));
    return p;
}

// The two microphones made one: right moved by the lag (within +-10 ms) that best lines them up over the first 0.3 s
// after the onset, so a spaced pair cannot cancel. `corr` is how alike they are at that lag; below 0.5 the louder
// microphone is taken alone (lag 1000 left, -1000 right).
static Vec to_mono(const Vec& l, const Vec& r, int* lag_out, double* corr) {
    size_t on = std::min(onset_of(l), onset_of(r)), n = std::min((size_t)(0.3 * RATE), l.size() - on);
    int best = 0;
    double best_c = -2;
    for (int lag = -441; lag <= 441; ++lag) {
        double s = 0, a = 0, b = 0;
        for (size_t i = on; i < on + n; ++i) {
            long j = (long)i + lag;
            if (j < 0 || (size_t)j >= r.size()) continue;
            s += l[i] * r[(size_t)j]; a += l[i] * l[i]; b += r[(size_t)j] * r[(size_t)j];
        }
        double c = s / std::sqrt(a * b + 1e-30);
        if (c > best_c) { best_c = c; best = lag; }
    }
    if (corr) *corr = best_c;
    if (lag_out) *lag_out = best;
    if (best_c < 0.5) {                     // too unlike to sum without combing: the microphone heard more strongly
        double el = 0, er = 0;
        for (size_t i = on; i < on + n; ++i) { el += l[i] * l[i]; er += r[i] * r[i]; }
        if (lag_out) *lag_out = el >= er ? 1000 : -1000;        // 1000: left alone, -1000: right alone
        return el >= er ? l : r;
    }
    Vec m(l.size());
    for (size_t i = 0; i < l.size(); ++i) {
        long j = (long)i + best;
        m[i] = 0.5 * (l[i] + (j >= 0 && (size_t)j < r.size() ? r[(size_t)j] : 0.0));
    }
    return m;
}

// RMS level in dB of windows of `win` frames.
static Vec window_db(const Vec& x, size_t win) {
    Vec d;
    for (size_t i = 0; i + win <= x.size(); i += win) {
        double s = 0;
        for (size_t k = i; k < i + win; ++k) s += x[k] * x[k];
        d.push_back(10 * std::log10(s / (double)win + 1e-20));
    }
    return d;
}

struct Sounding { size_t onset, end; double peak_db, floor_db; };

// Where it starts and where it has died away: the last 5 ms window above max(peak - tail_db, floor + 6 dB).
static Sounding sounding(const Vec& x, double tail_db) {
    Sounding s;
    s.onset = onset_of(x);
    s.peak_db = 20 * std::log10(peak_of(x) + 1e-12);
    size_t win = (size_t)(0.005 * RATE);
    Vec d = window_db(x, win);
    Vec sorted = d;
    std::sort(sorted.begin(), sorted.end());
    s.floor_db = sorted.empty() ? -120 : sorted[sorted.size() / 20];     // the quietest 5 %
    double top = -200;
    for (double v : d) top = std::max(top, v);
    double thr = std::max(top - tail_db, s.floor_db + 6.0);
    size_t last = 0;
    for (size_t i = 0; i < d.size(); ++i) if (d[i] > thr) last = i;
    s.end = std::min(x.size(), (last + 1) * win);
    if (s.end <= s.onset) s.end = std::min(x.size(), s.onset + win);
    return s;
}

static void analyze_one(const char* path) {
    Vec l, r;
    read_wav(path, l, r);
    int lag;
    double corr;
    Vec m = to_mono(l, r, &lag, &corr);
    Sounding s = sounding(m, 54.0);
    double st = k_loudness(m, s.onset, (size_t)(0.2 * RATE));
    double lt = k_loudness(m, s.onset, s.end - s.onset);
    std::printf("{\"file\": \"%s\", \"frames\": %zu, \"onset_ms\": %.1f, \"len_ms\": %.0f, \"peak_db\": %.2f, "
                "\"k200\": %.2f, \"kall\": %.2f, \"floor_db\": %.1f, \"lag\": %d, \"corr\": %.3f}\n",
                path, m.size(), 1000.0 * s.onset / RATE, 1000.0 * (s.end - s.onset) / RATE, s.peak_db, st, lt,
                s.floor_db, lag, corr);
}


// The level every 50 ms (dB, one line) and the brightness of the first 100 ms after the onset, for slicing long
// recordings and naming strikes (zero crossings a second over the first 100 ms: how bright the strike is).
static void envelope_one(const char* path) {
    Vec l, r;
    read_wav(path, l, r);
    Vec m = to_mono(l, r, 0, 0);
    Vec d = window_db(m, (size_t)(0.05 * RATE));
    size_t zc = 0, on = onset_of(m);
    for (size_t i = on + 1; i < std::min(m.size(), on + (size_t)(0.1 * RATE)); ++i) if ((m[i - 1] < 0) != (m[i] < 0)) ++zc;
    std::printf("%s zc/s=%.0f |", path, zc / 0.1);
    for (double v : d) std::printf(" %.0f", v);
    std::printf("\n");
}

// A digital dropout in the recording (the recorder's, not the instrument's): a stretch of 1.5 ms windows more than
// 30 dB under the sound on both sides (above -50 dBFS within 15 ms), held near a value rather than carrying room
// noise. Each is bridged with the sound just before it, its own length plus 3 ms back, crossfaded in and out at equal
// power over 1.5 ms. Answers how many it bridged, with each one's time and length (ms) in `found`.
static int repair_dropouts(Vec& m, std::vector<double>& found) {
    size_t win = (size_t)(0.0015 * RATE), f = win;
    std::vector<double> lv, step;
    for (size_t i = 0; i + win <= m.size(); i += win) {
        double e = 0, d = 0;
        for (size_t k = i; k < i + win; ++k) { e += m[k] * m[k]; if (k > i) d += std::fabs(m[k] - m[k - 1]); }
        lv.push_back(10 * std::log10(e / (double)win + 1e-20));
        step.push_back(d / (double)win);
    }
    int count = 0;
    for (size_t j = 10; j + 10 < lv.size(); ++j) {
        double before = -200, after = -200;
        for (size_t q = j - 10; q + 1 < j; ++q) before = std::max(before, lv[q]);
        for (size_t q = j + 2; q < j + 10; ++q) after = std::max(after, lv[q]);
        if (!(before > -50 && after > -50 && lv[j] < std::min(before, after) - 30 && step[j] < 1e-4)) continue;
        size_t a = j, b = j + 1;                          // the run of such windows, and one more each side
        while (a > 1 && lv[a - 1] < std::min(before, after) - 20) --a;
        while (b + 1 < lv.size() && lv[b] < std::min(before, after) - 20) ++b;
        size_t g0 = (a - 1) * win, g1 = (b + 1) * win, len = g1 - g0, back = len + 2 * f;
        if (g0 < back + f || g1 + f > m.size()) continue;
        Vec y = m;
        for (size_t t = g0 - f; t < g1 + f; ++t) {
            double copy = m[t - back], w = 1.0;           // the copy's share: rising over f before g0, falling over f after g1
            if (t < g0) w = std::sin(0.5 * M_PI * (double)(t - (g0 - f)) / (double)f);
            else if (t >= g1) w = std::cos(0.5 * M_PI * (double)(t - g1) / (double)f);
            y[t] = copy * w + m[t] * std::sqrt(1 - w * w);
        }
        m = y;
        found.push_back(1000.0 * (double)g0 / RATE);
        found.push_back(1000.0 * (double)len / RATE);
        ++count;
        j = b + 10;
    }
    return count;
}

static double arg(const std::map<std::string, std::string>& a, const char* k, double dflt) {
    std::map<std::string, std::string>::const_iterator it = a.find(k);
    return it == a.end() ? dflt : std::atof(it->second.c_str());
}

static void build(const char* in, const char* out, const std::map<std::string, std::string>& a) {
    Vec l, r;
    read_wav(in, l, r);
    std::string ch = a.count("channel") ? a.find("channel")->second : "sum";
    int lag = 0;
    double corr = 1;
    Vec m = ch == "left" ? l : ch == "right" ? r : to_mono(l, r, &lag, &corr);
    std::vector<double> repaired;
    Vec as_recorded = m;                                  // the loudness is measured as recorded: a bridge moves no level
    repair_dropouts(m, repaired);
    // a region of a long recording; DC and rumble (a second-order high-pass, run forwards then backwards: no phase
    // shift at the attack); the gain
    double from = arg(a, "from", 0), len = arg(a, "len", 0), hp = arg(a, "hp", 25);
    double gain = std::pow(10, arg(a, "gain_db", 0) / 20);
    auto shape = [&](Vec x) {
        if (from > 0 || len > 0) {
            size_t f0 = std::min(x.size(), (size_t)(from * RATE));
            size_t f1 = len > 0 ? std::min(x.size(), f0 + (size_t)(len * RATE)) : x.size();
            x = Vec(x.begin() + (long)f0, x.begin() + (long)f1);
        }
        if (hp > 0) {
            Biquad f = high_pass(hp, 0.7071);
            for (double& v : x) v = f.run(v);
            Biquad g = high_pass(hp, 0.7071);
            for (size_t i = x.size(); i-- > 0;) x[i] = g.run(x[i]);
        }
        for (double& v : x) v *= gain;
        return x;
    };
    m = shape(m);
    // where it sounds
    Sounding s = sounding(m, arg(a, "tail_db", 54));
    double pre = arg(a, "pre_ms", 1.5) / 1000, most = arg(a, "most", 0);
    size_t start = a.count("from") || a.count("keep_start") ? 0 : (s.onset > (size_t)(pre * RATE) ? s.onset - (size_t)(pre * RATE) : 0);
    size_t end = s.end;
    if (most > 0) end = std::min(end, start + (size_t)(most * RATE));
    double fade = arg(a, "fade_ms", 0) / 1000;
    if (fade <= 0) fade = std::min(0.25, std::max(0.012, 0.15 * (double)(end - start) / RATE));
    size_t nf = std::min(end - start, (size_t)(fade * RATE));
    end = std::min(m.size(), end);
    bool reverse = arg(a, "reverse", 0) > 0;
    auto cut = [&](const Vec& x) {
        Vec y(x.begin() + (long)start, x.begin() + (long)end);
        size_t fin = std::min(y.size(), (size_t)(0.0005 * RATE));
        for (size_t i = 0; i < fin; ++i) y[i] *= (double)i / (double)fin;
        for (size_t i = 0; i < nf; ++i) {                 // cos^2 to 0 over the last nf frames
            double t = (double)(i + 1) / (double)nf;
            y[y.size() - nf + i] *= std::cos(0.5 * M_PI * t) * std::cos(0.5 * M_PI * t);
        }
        if (reverse) {
            std::reverse(y.begin(), y.end());
            size_t fo = std::min(y.size(), (size_t)(0.002 * RATE));  // the attack, now last, fades in 2 ms out
            for (size_t i = 0; i < fo; ++i) y[y.size() - 1 - i] *= (double)i / (double)fo;
        }
        return y;
    };
    Vec y = cut(m);
    double k200 = k_loudness(y, (size_t)(pre * RATE), (size_t)(0.2 * RATE));
    double kall = k_loudness(y, 0, y.size());
    if (!repaired.empty()) {                              // the same steps on the recording as it was
        Vec r = cut(shape(as_recorded));
        k200 = k_loudness(r, (size_t)(pre * RATE), (size_t)(0.2 * RATE));
        kall = k_loudness(r, 0, r.size());
    }
    int rate = (int)arg(a, "rate", 44100);
    if (rate != 44100) y = resample_ratio(y, 44100.0 / rate);
    double p = peak_of(y), norm = p > 0 ? std::pow(10, -0.5 / 20) / p : 1;
    for (double& v : y) v *= norm;
    std::vector<int16_t> pcm(y.size());
    for (size_t i = 0; i < y.size(); ++i) {
        double v = std::floor(y[i] * 32768.0 + 0.5);
        pcm[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    FILE* f = std::fopen(out, "wb");
    if (!f) fail("cannot write the output");
    if (!pcm.empty()) std::fwrite(&pcm[0], 2, pcm.size(), f);
    std::fclose(f);
    // norm_db: what normalising added; the engine takes it back off (with the library's balance on top)
    std::string rep = "[";
    for (size_t i = 0; i < repaired.size(); i += 2) {
        char one[48];
        std::snprintf(one, sizeof one, "%s[%.1f, %.1f]", i ? ", " : "", repaired[i], repaired[i + 1]);
        rep += one;
    }
    rep += "]";
    std::printf("{\"repaired\": %s, \"out\": \"%s\", \"frames\": %zu, \"rate\": %d, \"ms\": %.1f, \"norm_db\": %.3f, \"k200\": %.2f, "
                "\"kall\": %.2f, \"src_peak_db\": %.2f, \"lag\": %d, \"corr\": %.3f}\n", rep.c_str(), out, pcm.size(), rate,
                1000.0 * pcm.size() / rate, 20 * std::log10(norm), k200, kall, 20 * std::log10(p + 1e-12), lag, corr);
}

int main(int argc, char** argv) {
    if (argc >= 3 && !std::strcmp(argv[1], "analyze")) {
        for (int i = 2; i < argc; ++i) analyze_one(argv[i]);
        return 0;
    }
    if (argc >= 3 && !std::strcmp(argv[1], "envelope")) {
        for (int i = 2; i < argc; ++i) envelope_one(argv[i]);
        return 0;
    }
    if (argc >= 4 && !std::strcmp(argv[1], "build")) {
        std::map<std::string, std::string> a;
        for (int i = 4; i < argc; ++i) {
            const char* eq = std::strchr(argv[i], '=');
            if (eq) a[std::string(argv[i], (size_t)(eq - argv[i]))] = eq + 1;
        }
        build(argv[2], argv[3], a);
        return 0;
    }
    std::fprintf(stderr, "usage: trinket_prep analyze <in.wav>... | build <in.wav> <out.raw> key=value...\n");
    return 2;
}
