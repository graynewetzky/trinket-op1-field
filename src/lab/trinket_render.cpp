// TRINKET on the computer: renders a score (tests/trinket_host.h) through the engine exactly as compiled for the
// unit (trinket_core.h). Nothing here proves anything about the OP-1 Field.
//
//   trinket_render <bank folder> <score> <out.wav> [gain dB]   a 44.1 kHz 16-bit stereo WAV, and a line of figures
//
// c++ -std=c++11 -O2 examples/trinket/lab/trinket_render.cpp -o trinket_render

#include "../tests/trinket_host.h"

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: trinket_render <bank folder> <score> <out.wav> [gain dB]\n");
        return 2;
    }
    bank_folder = argv[1];
    share.category = -1;
    share.rng = 0x7121CE7u;
    if (std::string(argv[2]) == "agecal") {        // trinket_render <banks> agecal <out.json>: what AGE costs
        // each category's strikes (not held, not reversed, not gestures), velocity 110, K-weighted over the loudest
        // 200 ms of the first second: the median change against AGE 0, at each knot, with no makeup of its own
        FILE* f = std::fopen(argv[3], "w");
        std::fprintf(f, "{\n");
        for (int c = 0; c < TK_CATEGORIES; ++c) {
            const TkCategory& cat = TK_CATEGORY[c];
            std::fprintf(f, "  \"%s\": [", TK_CATEGORY_NAME[c]);
            for (int knot = 0; knot <= 20; ++knot) {
                std::vector<double> d;
                for (int k = 0; k < TK_KEYS; ++k) {
                    int a = cat.keys[k];
                    if (a < 0 || cat.arts[a].gesture || cat.arts[a].flags) continue;
                    double l[2];
                    for (int pass = 0; pass < 2; ++pass) {
                        Settings s;
                        s.category = c;
                        s.age = pass ? knot * 5 : 0;
                        Score sc;
                        sc.tail = 1.0;
                        Note n; n.t = 0; n.len = 0.3; n.key = k; n.velocity = 110; n.s = s;
                        sc.notes.push_back(n);
                        std::vector<double> y = render(sc);
                        double best = -200;
                        for (size_t at = 0; at + (size_t)(0.2 * 88200) < y.size() / 2 && at < (size_t)(0.8 * 88200); at += 2205)
                            best = std::max(best, k_level(y, at, (size_t)(0.2 * 88200), 88200));
                        l[pass] = best;
                    }
                    d.push_back(l[1] - l[0]);
                }
                std::sort(d.begin(), d.end());
                std::fprintf(f, "%s%.2f", knot ? ", " : "", d[d.size() / 2]);
            }
            std::fprintf(f, "]%s\n", c + 1 < TK_CATEGORIES ? "," : "");
        }
        std::fprintf(f, "}\n");
        std::fclose(f);
        return 0;
    }
    Score s = read_score(argv[2]);
    std::vector<double> y = decimate(render(s));
    double gain = argc > 4 ? std::pow(10.0, std::atof(argv[4]) / 20) : 1.0;
    for (double& v : y) v *= gain;
    double peak = peak_of(y);
    write_wav(argv[3], y);
    std::printf("%s: %.1f s, peak %.1f dBFS, %d voices at most\n", argv[3], y.size() / 2 / 44100.0,
                20 * std::log10(peak + 1e-12), most_voices);
    return 0;
}
