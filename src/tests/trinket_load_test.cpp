// TRINKET's loader (trinket_load.h) on the computer, over the pack's own chunk files: a category comes in whole or not
// at all, a change waits for the old notes to fade before writing, quick changes, a missing file, the disk mode, no
// memory, and never a word written outside the slot. Nothing here proves anything about the OP-1 Field.
//
//   c++ -std=c++11 -O1 -g -fsanitize=address,undefined examples/trinket/tests/trinket_load_test.cpp -o load_test
//   ./load_test <bank folder>          (the folder trinket_library.py wrote: <cat>_bN.raw and trinket/sNN_CC.fnr)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../trinket_load.h"

static int checks, failures;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++failures; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static std::string folder;
static std::map<std::string, std::vector<unsigned char> > files;
static std::string hidden;              // a file the test takes away
static unsigned reads;

static int read_file(void*, const char* name, void* buffer, ff_u32 room) {
    if (hidden == name) return FF_NO_FILE;
    std::map<std::string, std::vector<unsigned char> >::iterator it = files.find(name);
    if (it == files.end()) {
        FILE* f = fopen((folder + "/trinket/" + name).c_str(), "rb");
        if (!f) return FF_NO_FILE;
        std::vector<unsigned char> d;
        unsigned char buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
        fclose(f);
        it = files.insert(std::make_pair(std::string(name), d)).first;
    }
    if (it->second.size() > room) return FF_TOO_LARGE;
    memcpy(buffer, it->second.data(), it->second.size());
    ++reads;
    return (int)it->second.size();
}

enum { CANARY = 4096 };
static unsigned char* memory_all;
static unsigned char* memory;
static TkShare share;
static TkLoader L;
static unsigned ms;

static int step(int want, unsigned disk = 0, int give_memory = 1) {
    FfEvent ev;
    unsigned done = tk_loader_step(&L, &share, give_memory ? memory : 0, want, disk, ms, 0, &read_file, 0, &ev);
    ms += 16;                                            // a frame
    return (int)done;
}

static bool canary_whole() {
    for (int i = 0; i < CANARY; ++i)
        if (memory_all[i] != 0xA5 || memory_all[CANARY + TK_SLOT_BYTES + i] != 0xA5) return false;
    return true;
}

static bool banks_match(int c) {
    static const char* const lower[8] = {"chime", "block", "bell", "shake", "scrape", "jingle", "skin", "junk"};
    for (unsigned b = 0; b < TK_CATEGORY[c].banks; ++b) {
        char name[64];
        snprintf(name, sizeof name, "%s/%s_b%u.raw", folder.c_str(), lower[c], b);
        FILE* f = fopen(name, "rb");
        if (!f) return false;
        std::vector<short> d(TK_CATEGORY[c].bank_frames[b]);
        size_t got = fread(d.data(), 2, d.size(), f);
        fclose(f);
        if (got != d.size() || !share.bank[b] || memcmp(share.bank[b], d.data(), d.size() * 2)) return false;
        const unsigned char* p = (const unsigned char*)share.bank[b];
        if (p < memory + TK_STAGING || p + d.size() * 2 > memory + TK_SLOT_BYTES) return false;
    }
    return true;
}

// Steps until category c is in; answers the frames it took (-1 never). Checks that nothing of it is handed to the
// audio before it is whole.
static int load_all(int c, int limit = 4000) {
    for (int f = 1; f <= limit; ++f) {
        int done = step(c);
        if (done) return f;
        if (share.category != -1 || share.bank[0] != 0) { CHECK(false, "a part of category %d handed to the audio", c); return -1; }
    }
    return -1;
}

int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: load_test <bank folder>\n"); return 2; }
    folder = argv[1];
    memory_all = (unsigned char*)malloc(TK_SLOT_BYTES + 2 * CANARY);
    memset(memory_all, 0xA5, TK_SLOT_BYTES + 2 * CANARY);
    memory = memory_all + CANARY;
    tk_loader_init(&L);
    share.category = -1;

    // no memory yet: nothing happens
    for (int i = 0; i < 10; ++i) CHECK(step(0, 0, 0) == 0 && reads == 0 && share.category == -1, "no memory: nothing read");

    // every category, one after another: whole, its banks byte for byte the built ones, inside the slot
    unsigned most_frames = 0, most_reads = 0;
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        unsigned gen = share.gen, r0 = reads;
        int frames = load_all(c);
        CHECK(frames > 0, "category %d never came in", c);
        CHECK(share.gen == gen + 1u, "category %d: the generation counts on once", c);
        CHECK(share.category == c && banks_match(c), "category %d's banks", c);
        CHECK(canary_whole(), "category %d: a word written outside the slot", c);
        if ((unsigned)frames > most_frames) most_frames = (unsigned)frames;
        if (reads - r0 > most_reads) most_reads = reads - r0;
        CHECK(tk_loader_percent(&L) == 100, "percent when in");
    }
    printf("a category comes in after %u frames at most (%u chunk files; %d ms of waiting first)\n", most_frames, most_reads, (int)TK_QUIET_MS);

    // a change: the audio lets go at once, and nothing is written while its notes fade
    {
        std::vector<unsigned char> before(memory, memory + TK_SLOT_BYTES);
        step(6);
        CHECK(share.category == -1 && share.bank[0] == 0, "a change: the audio lets go at once");
        unsigned started = ms;
        while (ms - started < (unsigned)TK_QUIET_MS - 16u) step(6);
        CHECK(memcmp(before.data(), memory, TK_SLOT_BYTES) == 0, "nothing written while the old notes fade");
        CHECK(load_all(6) > 0 && banks_match(6), "then SKIN comes in whole");
    }

    // twelve quick changes, then one held: only the last comes in, never a part of any
    {
        for (int i = 0; i < 12; ++i) { step(i & 7); CHECK(share.category == -1 && share.bank[0] == 0, "quick changes: nothing handed over"); }
        CHECK(load_all(3) > 0 && share.category == 3 && banks_match(3), "the last change comes in whole");
        CHECK(canary_whole(), "quick changes: nothing outside the slot");
    }

    // the same category asked for again: nothing read, nothing let go
    {
        unsigned r0 = reads, gen = share.gen;
        for (int i = 0; i < 20; ++i) step(3);
        CHECK(reads == r0 && share.gen == gen && share.category == 3, "the same category: nothing read");
        for (int i = 0; i < 20; ++i) step(-1);
        CHECK(share.category == 3, "nothing wanted: the category stays");
    }

    // a missing chunk: the category is not handed over; the files back and the disk mode closed: it comes in
    {
        char name[16];
        ff_chunk_name(name, TK_CATEGORY[5].first_id + 1, 3);
        hidden = name;
        int frames = load_all(5, 600);
        CHECK(frames < 0 && share.category == -1, "a missing file: the category is not handed over");
        CHECK(L.phase == (tk_u32)TK_FAILED && tk_loader_bad(&L) > 0, "a missing file is said");
        hidden.clear();
        for (int i = 0; i < 5; ++i) step(5, 1);         // the disk mode: nothing read
        unsigned r0 = reads;
        for (int i = 0; i < 5; ++i) step(5, 1);
        CHECK(reads == r0, "the disk mode: nothing read");
        tk_loader_disk_closed(&L);
        CHECK(load_all(5) > 0 && banks_match(5), "the files back: JINGLE comes in");
    }

    CHECK(canary_whole(), "never a word outside the slot");
    printf("%d checks, %d failures\n", checks, failures);
    free(memory_all);
    return failures ? 1 : 0;
}
