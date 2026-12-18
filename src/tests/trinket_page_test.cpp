// TRINKET's page and keys on the computer, painted by the base's own helpers (module/build_r6b_paint.cpp; REEL's page
// test is the model). With a folder as argument it also writes each state there as a BMP picture (2x). It proves the
// layout, the painter's economy and the key logic, nothing about the unit's screen.
//
//   c++ -std=c++11 -O1 -DOP1F_HOST -I examples/trinket/tests -include examples/trinket/tests/host_paint_pre.h \
//       -c module/build_r6b_paint.cpp -o paint.o
//   c++ -std=c++11 -O1 examples/trinket/tests/trinket_page_test.cpp paint.o -o page_test && ./page_test [folder]
#include <stdio.h>
#include <string.h>

#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
extern "C" {
void base_paint_box(void*, int, int, int, int, unsigned);
void base_paint_block(void*, int, int, int, int, const unsigned short*, int, int);
int base_paint_text(void*, int, int, const char*, unsigned, int);
}
static unsigned short canvas[480 * 256];
extern "C" unsigned op1f_cards_calling() { return 1; }
extern "C" void* op1f_cards_canvas() { return canvas; }
static int checks, failures, outside;
static long pixels;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)
extern "C" void host_put(unsigned short* at, unsigned short value) {
    long i = (long)(at - canvas);
    if (i < 0 || i >= 480L * 256L || (i & 255) >= 224) { ++outside; return; }
    ++pixels;
    canvas[i] = value;
}

struct Text { int x, y, w, h; char s[80]; };
static Text texts[200];
static int text_count;

static void inside(int x, int y, int w, int h) { if (x < 0 || y < 0 || x + w > 480 || y + h > 224) ++outside; }
static void op1f_paint_box(void* c, int x, int y, int w, int h, unsigned colour) { inside(x, y, w, h); base_paint_box(c, x, y, w, h, colour); }
static int op1f_paint_text(void* c, int x, int y, const char* s, unsigned colour, int scale) {
    int w = base_paint_text(c, x, y, s, colour, scale);
    inside(x, y, w, 7 * scale);
    if (text_count < 200) {
        Text* t = &texts[text_count++];
        t->x = x; t->y = y; t->w = w; t->h = 7 * scale;
        snprintf(t->s, sizeof t->s, "%s", s);
    }
    return w;
}

#include "../trinket_core.h"
#include "../trinket_ui.h"

static int shows(const char* s) { for (int i = 0; i < text_count; ++i) if (strstr(texts[i].s, s)) return 1; return 0; }
static int overlaps() {
    for (int i = 0; i < text_count; ++i)
        for (int j = i + 1; j < text_count; ++j) {
            const Text* a = &texts[i]; const Text* b = &texts[j];
            if (a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h) {
                printf("overlap: '%s' and '%s'\n", a->s, b->s);
                return 1;
            }
        }
    return 0;
}

static const char* folder;

static void save(const char* name) {               // a 24-bit BMP, twice the size, as the screen faces the owner
    if (!folder) return;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bmp", folder, name);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    const int W = 960, H = 448, row = W * 3;
    unsigned char head[54] = {'B', 'M'};
    unsigned size = 54u + (unsigned)(row * H);
    memcpy(head + 2, &size, 4);
    head[10] = 54; head[14] = 40;
    int w = W, h = H;
    memcpy(head + 18, &w, 4); memcpy(head + 22, &h, 4);
    head[26] = 1; head[28] = 24;
    fwrite(head, 1, 54, f);
    for (int y = H - 1; y >= 0; --y)
        for (int x = 0; x < W; ++x) {
            unsigned short p = canvas[((479 - (x >> 1)) << 8) + (y >> 1)];
            unsigned char bgr[3] = {(unsigned char)((p & 31) << 3), (unsigned char)(((p >> 5) & 63) << 2), (unsigned char)((p >> 11) << 3)};
            fwrite(bgr, 1, 3, f);
        }
    fclose(f);
}

static TkView base_view(int cat) {
    TkView v;
    memset(&v, 0, sizeof v);
    for (int i = 0; i < TK_VALUES; ++i) v.value[i] = TK_VALUE_REST[i];
    v.value[TK_V_SOURCE] = cat;
    v.loading = -1;
    v.key = -1;
    v.ready = 1;
    v.budget = 40000; v.ask = TK_SLOT_BYTES; v.voice_bytes = 8864;
    return v;
}

static void whole(const TkView* v, const char* name, int small_ok = 0) {
    TkPainted p;
    memset(&p, 0, sizeof p);
    memset(canvas, 0, sizeof canvas);
    text_count = 0;
    outside = 0;
    tk_paint(canvas, v, &p, 0);
    CHECK(outside == 0, name);
    CHECK(!overlaps(), name);
    for (int i = 0; i < text_count; ++i)
        if (texts[i].h < 14 && !small_ok) { printf("small: '%s' in %s\n", texts[i].s, name); CHECK(0, "nothing to read under 14 px"); }
    save(name);
}

int main(int argc, char** argv) {
    folder = argc > 1 ? argv[1] : 0;
    // every category's page, before a key and while playing
    for (int c = 0; c < TK_CATEGORIES; ++c) {
        TkView v = base_view(c);
        char name[40];
        snprintf(name, sizeof name, "%d_%s", c + 1, TK_CATEGORY_NAME[c]);
        for (char* p = name; *p; ++p) *p = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p);
        whole(&v, name);
        CHECK(shows("TRINKET") && shows(TK_CATEGORY_NAME[c]) && shows("LOCKED") && shows("SOURCE") && shows("PITCH") &&
              shows("DAMP") && shows("AGE") && shows("PLAY A KEY"), "the page's words");
        // playing: a key struck, three keys lit, the trace
        v.key = c == 0 ? 12 : 19;
        v.lit[v.key] = 3; v.lit[2] = 2; v.lit[7] = 1;
        for (int i = 0; i < UI_TRACE; ++i) v.trace[i] = (unsigned)((i * 7) % 13);
        v.value[TK_V_MODE] = c & 1 ? TK_HUMAN : TK_LOCKED;
        v.value[TK_V_REVERSE] = c == 5;
        v.value[TK_V_AGE] = 10 * c;
        v.value[TK_V_PITCH] = 38 + 3 * c;
        snprintf(name + strlen(name), 8, "_play");
        whole(&v, name);
        int a = TK_CATEGORY[c].keys[v.key];
        CHECK(shows(TK_ART_NAMES[c][a]), "the struck key's articulation");

        if (c == 5) CHECK(shows("REVERSE") && shows("TAKE") == 0, "REVERSE badge");
        if (c & 1) CHECK(shows("HUMAN"), "HUMAN badge");
    }
    // the shift page
    TkView s = base_view(1);
    s.shift = 1; s.value[TK_V_STRETCH] = 125; s.value[TK_V_SPACE] = 30;
    whole(&s, "shift");
    CHECK(shows("STRETCH") && shows("ATTACK") && shows("DYNAMICS") && shows("SPACE"), "the shift page");
    CHECK(shows("125%"), "the STRETCH column shows STRETCH");
    // STRETCH (pack 4): its percent; said, and dim, where the last key struck does not stretch
    TkView t = base_view(5);
    t.shift = 1; t.key = 12; t.value[TK_V_STRETCH] = 150;
    whole(&t, "shift_stretch_roll");
    CHECK(shows("150%") && shows("STRETCH 150%"), "STRETCH on a roll");
    t.key = 0;
    whole(&t, "shift_stretch_strike");
    CHECK(shows("NO STRETCH"), "a strike: no stretch, said");
    // PITCH: whole semitones, signed
    TkView pv = base_view(1);
    pv.value[TK_V_PITCH] = TK_VALUE_OF_SEMI[12 + 7];
    whole(&pv, "pitch_up_7");
    CHECK(shows("+7 ST"), "PITCH +7 ST");
    pv.value[TK_V_PITCH] = 0;
    whole(&pv, "pitch_down_12");
    CHECK(shows("-12 ST"), "PITCH -12 ST");
    // the tan knob's click, said large
    TkView fl = base_view(3);
    fl.flash = 2; fl.value[TK_V_MODE] = TK_HUMAN;
    whole(&fl, "mode_flash_human");
    CHECK(shows("NEW TAKE, SLIGHT DRIFT"), "HUMAN chosen: said");
    // every turn of PITCH lands on the next semitone, from -12 to +12 and back, none skipped
    {
        int value = TK_VALUE_OF_SEMI[0], ok = 1;
        for (int s2 = -11; s2 <= 12; ++s2) { value = tk_turned(TK_V_PITCH, value, 1); if (TK_SEMI_OF[value] != s2) ok = 0; }
        for (int s2 = 11; s2 >= -12; --s2) { value = tk_turned(TK_V_PITCH, value, -1); if (TK_SEMI_OF[value] != s2) ok = 0; }
        CHECK(ok, "PITCH: a semitone a detent, both ways");
        CHECK(TK_SEMI_OF[50] == 0 && TK_SEMI_OF[tk_turned(TK_V_PITCH, 53, 0)] == 1, "PITCH: 50 is 0; an old 53 plays +1");
        int st = 100, ok2 = 1;
        for (int k = 1; k <= 20; ++k) { st = tk_turned(TK_V_STRETCH, st, 1); if (st != (100 + 5 * k > 200 ? 200 : 100 + 5 * k)) ok2 = 0; }
        CHECK(ok2, "STRETCH: 5 % a detent, held at 200");
    }
    // loading, and its troubles
    TkView l = base_view(6);
    l.loading = 6; l.percent = 45; l.ready = 0;
    whole(&l, "loading");
    CHECK(shows("LOADING SKIN 45%"), "loading");
    l.bad = 1;
    whole(&l, "missing");
    CHECK(shows("FILES MISSING"), "missing files");
    TkView r = base_view(0);
    r.refused = 1;
    whole(&r, "no_memory");
    CHECK(shows("NO MEMORY"), "memory refused");
    // the factory sounds' list
    TkView f = base_view(5);
    f.sounds = 1; f.sound_at = 9;
    whole(&f, "sounds");
    CHECK(shows("FACTORY SOUNDS") && shows("GUIRO GRIT") && shows("PRISTINE"), "the sounds' list");
    // Help, every page
    for (unsigned page = 0; page < (unsigned)UI_HELP_PAGES; ++page) {
        TkView h = base_view(page == 2u ? 4 : 6);
        h.help = 1; h.help_page = page;
        h.mean[0] = 21000; h.worst[0] = 33000; h.blocks[0] = 12000; h.mean[1] = 26000; h.worst[1] = 38000; h.blocks[1] = 400;
        h.load_ms = 840; h.loads = 3; h.used_kb = 1990;
        char name[24];
        snprintf(name, sizeof name, "help_%u", page + 1u);
        whole(&h, name);
        CHECK(shows("/8"), "Help's page count");
    }
    // the painter's economy: a held frame with nothing changed paints nothing; a key lit repaints only the keyboard
    {
        TkView v = base_view(2);
        TkPainted p;
        memset(&p, 0, sizeof p);
        unsigned n = tk_paint(canvas, &v, &p, 0);
        CHECK(n >= 9, "a whole picture");
        CHECK(tk_paint(canvas, &v, &p, 1) == 0, "nothing changed: nothing painted");
        v.lit[4] = 2;
        CHECK(tk_paint(canvas, &v, &p, 1) == 1, "a key lit: the keyboard alone");
        v.value[TK_V_AGE] = 60;
        CHECK(tk_paint(canvas, &v, &p, 1) == 1, "AGE turned: its column alone");
    }
    // the keys: clicks, turns, the list, Help
    {
        TkKeys k;
        memset(&k, 0, sizeof k);
        CHECK(tk_ui_key(&k, UI_TURN, 3, 2048, 1, 0) && k.turns[3] == 2048, "AGE's knob");
        CHECK(tk_ui_key(&k, UI_TURN, 0, -1024, 1, 1) && k.turns[4] == -1024, "STRETCH, with shift");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_BLUE, 0, 1, 0) && k.categories == 1, "blue: next category");
        CHECK(tk_ui_key(&k, UI_DOWN_SHIFT, UI_CLICK_BLUE, 0, 1, 1) && k.categories == 0, "shift blue: back");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_TAN, 0, 1, 0) && k.modes == 1, "tan: mode");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_WHITE, 0, 1, 0) && k.reverses == 1, "white: reverse");
        CHECK(!tk_ui_key(&k, UI_DOWN, 30, 0, 1, 0), "a keyboard key goes on to the unit");
        CHECK(!tk_ui_key(&k, UI_DOWN, UI_KEY_T1, 0, 1, 0), "T1 goes on to the unit");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_ORANGE, 0, 1, 0) && k.sounds, "orange: the list");
        CHECK(tk_ui_key(&k, UI_TURN, 0, 3072, 1, 0) && k.sound_turns == 3072 && k.turns[0] == 0, "the list takes the blue knob");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_ORANGE, 0, 1, 0) && k.loads == 1 && !k.sounds, "orange again: set, closed");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_CLICK_ORANGE, 0, 1, 0) && tk_ui_key(&k, UI_DOWN, UI_CLICK_TAN, 0, 1, 0) && k.loads == 1 && !k.sounds && k.modes == 1, "another click: back, unchanged");
        CHECK(tk_ui_key(&k, UI_DOWN, UI_KEY_HELP, 0, 1, 0) && k.help, "Help");
        CHECK(tk_ui_key(&k, UI_TURN, 0, 2048, 1, 0) && k.help_page == 2, "Help's pages");
        CHECK(!tk_ui_key(&k, UI_UP, UI_KEY_HELP, 0, 1, 0) && !k.help, "Help let go");
        CHECK(!tk_ui_key(&k, UI_TURN, 3, 1024, 0, 0), "not our page: nothing taken");
    }
    // the factory sounds: every value in its range, each name fits the list
    for (int i = 0; i < TK_SOUNDS; ++i) {
        for (int k = 0; k < TK_VALUES; ++k) {
            int x = TK_SOUND[i].values[k];
            CHECK((k == TK_V_SOURCE && x == TK_SOUND_KEEP) || (x >= 0 && x <= TK_VALUE_HIGH[k]), "a factory sound's value out of range");
        }
        CHECK(ui_width(TK_SOUND[i].name, 2) <= 214, "a factory sound's name too long");
        CHECK(TK_SOUND[i].values[TK_V_STRETCH] == 100, "a factory sound not at STRETCH 100");
    }
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
