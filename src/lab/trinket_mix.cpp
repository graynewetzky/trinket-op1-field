// TRINKET's audition mixer, for the computer: puts TRINKET's rendered parts (each a pass, as each would be a tape
// track) over a backing of one-shots (a VCSL drum kit and upright piano, CC0) and brings the whole to one loudness.
// It is for listening only: none of it is in the engine.
//
//   trinket_mix <out.wav> <target LUFS> [part:<wav>:<gain dB>] ... [events:<file>]
//
// An events file has one line per hit: <time s> <recording.wav> <gain dB> <speed> <pan -1..1> <length s> <low pass Hz>
// (a length of 0 plays the whole recording; a low pass of 0 none). The sum is brought to the target (K-weighted,
// integrated over the whole) and held under -1 dBFS by a soft limit above -6 dBFS.
//
// c++ -std=c++11 -O2 examples/trinket/lab/trinket_mix.cpp -o trinket_mix

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef std::vector<double> Vec;
static const double RATE = 44100.0;

// 16- or 24-bit PCM, mono or stereo, at 44.1 kHz (what VCSL and trinket_render give): interleaved stereo
static Vec read_wav(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { std::fprintf(stderr, "cannot open %s\n", path.c_str()); std::exit(2); }
    std::vector<unsigned char> raw;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) raw.insert(raw.end(), buf, buf + n);
    std::fclose(f);
    size_t at = 12;
    int channels = 0, bits = 0, rate = 0;
    const unsigned char* data = 0;
    size_t bytes = 0;
    while (at + 8 <= raw.size()) {
        uint32_t size = raw[at + 4] | raw[at + 5] << 8 | raw[at + 6] << 16 | (uint32_t)raw[at + 7] << 24;
        if (!std::memcmp(&raw[at], "fmt ", 4)) {
            channels = raw[at + 10] | raw[at + 11] << 8;
            rate = raw[at + 12] | raw[at + 13] << 8 | raw[at + 14] << 16;
            bits = raw[at + 22] | raw[at + 23] << 8;
        } else if (!std::memcmp(&raw[at], "data", 4)) {
            data = &raw[at + 8];
            bytes = std::min((size_t)size, raw.size() - at - 8);
        }
        at += 8 + size + (size & 1);
    }
    if (!data || rate != 44100 || (bits != 16 && bits != 24)) { std::fprintf(stderr, "%s: 44.1 kHz 16/24-bit only\n", path.c_str()); std::exit(2); }
    int w = bits / 8;
    size_t frames = bytes / (size_t)(w * channels);
    Vec y(frames * 2);
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c) {
            const unsigned char* p = data + (i * (size_t)channels + (size_t)(channels == 2 ? c : 0)) * (size_t)w;
            double v = bits == 16 ? (int16_t)(p[0] | p[1] << 8) / 32768.0
                                  : ((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) / 8388608.0;
            y[i * 2 + (size_t)c] = v;
        }
    return y;
}

static void write_wav(const char* path, const Vec& x) {
    FILE* f = std::fopen(path, "wb");
    uint32_t n = (uint32_t)(x.size() / 2), bytes = n * 4, riff = 36 + bytes, r = 44100, br = r * 4, fmt = 16;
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

static double k_integrated(const Vec& x) {        // BS.1770 K-weighting, no gating, stereo
    double k = std::tan(M_PI * 1681.974450955533 / RATE), q = 0.7071752369554196, g = std::pow(10, 3.999843853973347 / 20);
    double vb = std::pow(g, 0.4996667741545416), a0 = 1 + k / q + k * k;
    double b[3] = {(g + vb * k / q + k * k) / a0, 2 * (k * k - g) / a0, (g - vb * k / q + k * k) / a0};
    double a[3] = {1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0};
    double k2 = std::tan(M_PI * 38.13547087602444 / RATE), q2 = 0.5003270373238773, a02 = 1 + k2 / q2 + k2 * k2;
    double c2[3] = {1, 2 * (k2 * k2 - 1) / a02, (1 - k2 / q2 + k2 * k2) / a02};
    double s = 0;
    size_t frames = x.size() / 2;
    for (int c = 0; c < 2; ++c) {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
        for (size_t i = 0; i < frames; ++i) {
            double v = x[i * 2 + (size_t)c], y = b[0] * v + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2;
            x2 = x1; x1 = v; y2 = y1; y1 = y;
            double z = y - 2 * u1 + u2 - c2[1] * z1 - c2[2] * z2;
            u2 = u1; u1 = y; z2 = z1; z1 = z;
            s += z * z;
        }
    }
    return -0.691 + 10 * std::log10(s / (double)(frames ? frames : 1) + 1e-30);
}

static void add_at(Vec& mix, const Vec& part, size_t at, double gain) {
    if (mix.size() < (at + part.size() / 2) * 2) mix.resize((at + part.size() / 2) * 2, 0.0);
    for (size_t i = 0; i < part.size(); ++i) mix[at * 2 + i] += part[i] * gain;
}

// trinket_mix match <out.wav> <gap s> <wav> <wav> ...: each brought to the first's loudness (K-weighted, integrated),
// one after another with a gap: a level-matched comparison.
static int match(int argc, char** argv) {
    Vec mix;
    double gap = std::atof(argv[3]), ref = 0, peak = 0;
    for (int i = 4; i < argc; ++i) {
        Vec p = read_wav(argv[i]);
        double l = k_integrated(p);
        if (i == 4) ref = l;
        size_t at = mix.size() / 2 + (i == 4 ? 0 : (size_t)(gap * RATE));
        add_at(mix, p, at, std::pow(10, (ref - l) / 20));
        std::printf("  %s: %+.1f dB to match\n", argv[i], ref - l);
    }
    for (double v : mix) peak = std::max(peak, std::fabs(v));
    if (peak > 0.89) for (double& v : mix) v *= 0.89 / peak;
    write_wav(argv[2], mix);
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 5 && std::string(argv[1]) == "match") return match(argc, argv);
    if (argc < 4) { std::fprintf(stderr, "usage: trinket_mix <out.wav> <LUFS> part:<wav>:<dB>... events:<file>\n"); return 2; }
    double target = std::atof(argv[2]);
    Vec mix;
    std::map<std::string, Vec> cache;
    for (int i = 3; i < argc; ++i) {
        std::string a = argv[i];
        if (a.compare(0, 5, "part:") == 0) {
            size_t c = a.rfind(':');
            Vec p = read_wav(a.substr(5, c - 5));
            add_at(mix, p, 0, std::pow(10, std::atof(a.c_str() + c + 1) / 20));
        } else if (a.compare(0, 7, "events:") == 0) {
            FILE* f = std::fopen(a.c_str() + 7, "r");
            if (!f) { std::fprintf(stderr, "cannot read %s\n", a.c_str() + 7); return 2; }
            char line[2048];
            while (std::fgets(line, sizeof line, f)) {
                if (line[0] == '#' || line[0] == '\n') continue;
                double t, gdb, speed, pan, len, lp;
                char path[1600];
                if (std::sscanf(line, "%lf \"%1599[^\"]\" %lf %lf %lf %lf %lf", &t, path, &gdb, &speed, &pan, &len, &lp) != 7) continue;
                if (!cache.count(path)) cache[path] = read_wav(path);
                const Vec& src = cache[path];
                size_t frames = src.size() / 2, outn = (size_t)((double)frames / speed);
                if (len > 0) outn = std::min(outn, (size_t)(len * RATE) + (size_t)(0.04 * RATE));
                Vec y(outn * 2);
                double s0 = 0, s1 = 0, al = lp > 0 ? 1 - std::exp(-2 * M_PI * lp / RATE) : 1.0;
                double gl = std::cos((pan + 1) * M_PI / 4), gr = std::sin((pan + 1) * M_PI / 4);
                for (size_t k = 0; k < outn; ++k) {
                    double pos = (double)k * speed;
                    size_t j = (size_t)pos;
                    double fr = pos - (double)j;
                    if (j + 1 >= frames) break;
                    double l = src[j * 2] * (1 - fr) + src[j * 2 + 2] * fr, r = src[j * 2 + 1] * (1 - fr) + src[j * 2 + 3] * fr;
                    s0 += (l - s0) * al; s1 += (r - s1) * al;
                    double env = 1;
                    if (len > 0 && (double)k > len * RATE) env = std::max(0.0, 1 - ((double)k - len * RATE) / (0.04 * RATE));
                    double m = 0.5 * (s0 + s1);              // a one-shot sits as a mono source, panned
                    y[k * 2] = m * gl * env * 1.414;
                    y[k * 2 + 1] = m * gr * env * 1.414;
                }
                add_at(mix, y, (size_t)(t * RATE), std::pow(10, gdb / 20));
            }
            std::fclose(f);
        }
    }
    double l = k_integrated(mix), g = std::pow(10, (target - l) / 20);
    double peak = 0;
    for (double& v : mix) {
        v *= g;
        double a = std::fabs(v);
        if (a > 0.5) v = (v > 0 ? 1 : -1) * (0.5 + 0.39 * std::tanh((a - 0.5) / 0.39));   // soft above -6 dBFS, under -1
        peak = std::max(peak, std::fabs(v));
    }
    write_wav(argv[1], mix);
    std::printf("%s: %.1f s, %.1f LUFS before (%+.1f dB), peak %.1f dBFS\n", argv[1], mix.size() / 2 / RATE, l,
                20 * std::log10(g), 20 * std::log10(peak + 1e-12));
    return 0;
}
