// TRINKET: the page, the factory sounds, the Help sheet and the keys' logic (REEL's reel_ui.h is the model). Display
// and input threads only; the audio never sees this header. It includes nothing of the base: the includer declares
// op1f_paint_box, op1f_paint_text and OP1F_COLOUR first, and trinket_core.h for the tables.
//
// The page holds its picture (op1f_page_hold): in a held frame only what changed since that picture was last painted
// is painted again, element by element.
//
// The look: a vintage percussion library's drawer. A charcoal case, cream lettering, brass and aged wood:
//   head      TRINKET, the category (large), its place among the eight, LOCKED or HUMAN, REVERSE
//   middle    the category's instrument drawn small; the key last struck on this sound and what it plays; the level
//             of the sound's notes over the last seconds; the keyboard's 24 keys, each tinted by what kind of thing it
//             plays and lit while it sounds
//   status    loading, or a hint
//   columns   the four knobs (shift held: their second values), in the knobs' colours

#ifndef TRINKET_UI_H
#define TRINKET_UI_H

enum { UI_W = 480, UI_H = 224, UI_HELP_PAGES = 8, UI_DIAGNOSTICS = 7, UI_TRACE = 86 };

// ---------------------------------------------------------------- the factory sounds

// The base keeps bundled presets for synth engines only, so TRINKET's own are on its page: a click of the orange knob
// lists them, the dark blue knob picks one and the orange knob sets its values on the sound. PRISTINE keeps the
// category and puts every other value back to its start.
enum { TK_SOUNDS = 13, TK_SOUND_KEEP = -1 };
struct TkSound { const char* name; int values[TK_VALUES]; };
// (VARIATION's place, read by nothing since pack 4, set 0; STRETCH 100 %; PITCH on whole semitones: TEMPLE DUST's
// 46 is -1, which its old 44 played as -1.4)
//                                             source pitch damp age var attack dyn space mode       reverse stretch
static const TkSound TK_SOUND[TK_SOUNDS] = {
    {"DUSTY TAMB",     {5, 50, 0, 45, 0, 50, 50, 20, TK_HUMAN, 0, 100}},
    {"BACKBEAT TAMB",  {5, 50, 0, 25, 0, 50, 50, 10, TK_LOCKED, 0, 100}},
    {"SHAKER HUMAN",   {3, 50, 0, 30, 0, 50, 50, 15, TK_HUMAN, 0, 100}},
    {"CRUSHED SHAKER", {3, 50, 10, 80, 0, 50, 45, 0, TK_HUMAN, 0, 100}},
    {"CRATE CHIMES",   {0, 50, 0, 40, 0, 50, 50, 45, TK_LOCKED, 0, 100}},
    {"WOODBLOCK SOUL", {1, 50, 0, 50, 0, 50, 50, 20, TK_HUMAN, 0, 100}},
    {"TEMPLE DUST",    {1, 46, 20, 70, 0, 50, 50, 30, TK_LOCKED, 0, 100}},
    {"COWBELL 77",     {2, 50, 15, 60, 0, 55, 50, 10, TK_LOCKED, 0, 100}},
    {"AGOGO HUMAN",    {2, 50, 0, 35, 0, 50, 55, 25, TK_HUMAN, 0, 100}},
    {"GUIRO GRIT",     {4, 50, 0, 65, 0, 50, 50, 15, TK_HUMAN, 0, 100}},
    {"CONGA DUST",     {6, 50, 0, 55, 0, 50, 60, 20, TK_HUMAN, 0, 100}},
    {"JUNKYARD",       {7, 50, 0, 75, 0, 50, 50, 25, TK_HUMAN, 0, 100}},
    {"PRISTINE",       {TK_SOUND_KEEP, 50, 0, 0, 0, 50, 50, 0, TK_LOCKED, 0, 100}},
};

// A value turned by `detents`: PITCH a semitone a detent (its value the semitone's), STRETCH 5 % a detent, SOURCE a
// category, the others 2 a detent; held to the value's range.
static inline int tk_turned(unsigned index, int value, int detents) {
    if (index == (unsigned)TK_V_PITCH) {
        int s = TK_SEMI_OF[value < 0 ? 0 : value > 100 ? 100 : value] + detents;
        s = s < -12 ? -12 : s > 12 ? 12 : s;
        return TK_VALUE_OF_SEMI[s + 12];
    }
    if (index == (unsigned)TK_V_STRETCH) {
        int i = tk_stretch_index(value) + detents;
        return 50 + 5 * (i < 0 ? 0 : i > 30 ? 30 : i);
    }
    return value + (index == (unsigned)TK_V_SOURCE ? detents : 2 * detents);
}

// ---------------------------------------------------------------- the keys

enum { UI_DOWN = 1, UI_DOWN_SHIFT = 2, UI_UP = 3, UI_TURN = 4 };                 // the base's OP1F_ values
enum { UI_KEY_HELP = 0, UI_KEY_T1 = 6, UI_KEY_T4 = 9, UI_CLICK_BLUE = 54, UI_CLICK_TAN = 55, UI_CLICK_WHITE = 56,
       UI_CLICK_ORANGE = 57, UI_BLUE = 0 };

// Written by the input function only; the frame function applies what has changed since it last looked.
struct TkKeys {
    volatile unsigned help, help_page;  // Help held, and its page
    volatile unsigned clear;            // clicks that clear the diagnostics' figures
    volatile int turns[8];              // the knobs' turns, 1024 a detent: 0-3 without shift, 4-7 with it
    volatile int categories;            // clicks of the dark blue knob: +1 each, -1 with shift
    volatile unsigned modes, reverses;  // clicks of the tan and white knobs
    volatile unsigned sounds;           // the factory sounds' list is open
    volatile int sound_turns;           // the dark blue knob's turns while it is open
    volatile unsigned loads;            // clicks of the orange knob that set a sound
};

static inline int ui_is_click(unsigned key) { return key >= (unsigned)UI_CLICK_BLUE && key <= (unsigned)UI_CLICK_ORANGE; }

// Whether the page takes the event. The four knobs and their clicks are TRINKET's; the keyboard, T1 to T4 and every
// other key go on to the unit (the drum's keys play the notes). Holding Help shows the sheet (the dark blue knob pages
// it; on DIAGNOSTICS a click of the orange knob clears its figures).
static inline int tk_ui_key(TkKeys* k, unsigned what, unsigned key, int turn, unsigned mine, unsigned shift) {
    if (what == UI_UP && key == UI_KEY_HELP) { k->help = 0; return 0; }
    if (!mine) return 0;
    if (what == UI_DOWN && key == UI_KEY_HELP) { k->help_page = 0; k->help = 1; k->sounds = 0; return 1; }
    if (k->help) {
        if (what == UI_TURN) {
            if (key == UI_BLUE) {
                int page = (int)k->help_page + (turn >> 10);
                k->help_page = page < 0 ? 0u : page >= UI_HELP_PAGES ? UI_HELP_PAGES - 1u : (unsigned)page;
            }
            return 1;
        }
        if (what == UI_DOWN && key == UI_CLICK_ORANGE && k->help_page == (unsigned)UI_DIAGNOSTICS) k->clear = k->clear + 1u;
        return (what == UI_DOWN || what == UI_DOWN_SHIFT) && (ui_is_click(key) || (key >= UI_KEY_T1 && key <= UI_KEY_T4));
    }
    if (k->sounds) {                                    // the factory sounds' list
        if (what == UI_TURN) {
            if (key == UI_BLUE) k->sound_turns = k->sound_turns + turn;
            return 1;
        }
        if ((what == UI_DOWN || what == UI_DOWN_SHIFT) && ui_is_click(key)) {
            if (key == UI_CLICK_ORANGE) k->loads = k->loads + 1u;
            k->sounds = 0;
            return 1;
        }
        return 0;
    }
    if ((what == UI_DOWN || what == UI_DOWN_SHIFT) && ui_is_click(key)) {
        if (key == UI_CLICK_BLUE) k->categories = k->categories + (what == UI_DOWN_SHIFT ? -1 : 1);
        else if (key == UI_CLICK_TAN) k->modes = k->modes + 1u;
        else if (key == UI_CLICK_WHITE) k->reverses = k->reverses + 1u;
        else { k->sounds = 1; k->sound_turns = 0; }
        return 1;
    }
    if (what != UI_TURN || key > 3u) return 0;
    k->turns[key + (shift ? 4u : 0u)] = k->turns[key + (shift ? 4u : 0u)] + turn;
    return 1;
}

// ---------------------------------------------------------------- what a frame shows

struct TkView {
    int value[TK_VALUES];               // the sound's values as heard (as set for the discrete ones)
    unsigned shift, off, help, help_page, sounds, sound_at;
    unsigned waiting, refused;          // the memory not yet there; refused by the base
    int loading;                        // the category coming in (-1 none), its percent; banks missing or damaged
    unsigned percent, bad, ready;       // ready: the sound's category is the one in memory
    int key;                            // the last key struck on this sound, -1 none yet
    unsigned velocity;                  // its velocity
    unsigned flash;                     // LOCKED (1) or HUMAN (2) just chosen: said large for a moment; 0 not
    unsigned lit[TK_KEYS];              // each key's light, 0 to 3 (sounding, by level)
    unsigned trace[UI_TRACE];           // the sound's level, a column a frame, newest last, 0 to 14 pixels
    unsigned worst[2], mean[2], over[2], blocks[2];   // a sounding voice's blocks: held, a note's first
    unsigned load_ms, loads, used_kb, budget, ask, voice_bytes;
};

// ---------------------------------------------------------------- colours and words

#define UI_CASE OP1F_COLOUR(0x22, 0x1F, 0x1B)       // the charcoal case
#define UI_DEEP OP1F_COLOUR(0x18, 0x16, 0x13)
#define UI_LINE OP1F_COLOUR(0x3C, 0x36, 0x2E)
#define UI_CREAM OP1F_COLOUR(0xEE, 0xE4, 0xCC)
#define UI_CREAM_DIM OP1F_COLOUR(0xA6, 0x9A, 0x82)
#define UI_FAINT OP1F_COLOUR(0x6E, 0x66, 0x58)
#define UI_BRASS OP1F_COLOUR(0xC6, 0x9E, 0x56)
#define UI_BRASS_DIM OP1F_COLOUR(0x7C, 0x64, 0x3A)
#define UI_WOOD OP1F_COLOUR(0x6E, 0x47, 0x29)
#define UI_WOOD_DARK OP1F_COLOUR(0x45, 0x2D, 0x1B)
#define UI_WOOD_LIGHT OP1F_COLOUR(0x9C, 0x6C, 0x40)
#define UI_RUST OP1F_COLOUR(0xB4, 0x5C, 0x34)
#define UI_SAGE OP1F_COLOUR(0x7C, 0x98, 0x84)
#define UI_SKIN OP1F_COLOUR(0xE2, 0xD2, 0xAE)

// The four knobs: dark blue (almost black), tan, white, orange; a cap colour and a colour that reads on the case.
static const unsigned UI_CAP[4] = {OP1F_COLOUR(0x1C, 0x24, 0x38), OP1F_COLOUR(0xB8, 0x9C, 0x6E), OP1F_COLOUR(0xF2, 0xF0, 0xEA),
                                   OP1F_COLOUR(0xEE, 0x6E, 0x2C)};
static const unsigned UI_METER[4] = {OP1F_COLOUR(0x7E, 0x90, 0xB8), OP1F_COLOUR(0xC8, 0xAC, 0x7C), OP1F_COLOUR(0xF2, 0xF0, 0xEA),
                                     OP1F_COLOUR(0xEE, 0x6E, 0x2C)};

static const char* const UI_SUBTITLE[TK_CATEGORIES] = {"MARK TREE, BELL TREE", "WOODBLOCK, CLAVES, LOG", "COWBELL, AGOGO, BELLS",
                                                       "SHAKERS, CABASA", "GUIRO, VIBRASLAP, RATCHET", "TAMBOURINE, SLEIGH",
                                                       "CONGA, BONGO, DARBUKA", "BRAKE DRUM, ANVIL, CRATE"};
static const char* const UI_NAME[2][4] = {{"SOURCE", "PITCH", "DAMP", "AGE"}, {"STRETCH", "ATTACK", "DYNAMICS", "SPACE"}};
static const char* const UI_NOTE[TK_KEYS] = {"F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E",
                                              "F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"};

// What a key plays, by kind: a strike, a muted or damped one, a pitched variation, a roll or sweep held, a reversed
// sound, a gesture; or nothing.
enum { UI_NONE = 0, UI_STRIKE, UI_MUTED, UI_PITCHED, UI_HELD, UI_BACK, UI_GESTURE };
static const char* const UI_KIND[7] = {"", "STRIKE", "MUTED", "PITCHED", "ROLL", "REVERSED", "GESTURE"};

// Whether STRETCH changes what a key plays: a gesture's speed, or a recorded performance's (TK_STRETCHY).
static inline int ui_stretches(int category, int key) {
    if (category < 0 || category >= TK_CATEGORIES || key < 0 || key >= TK_KEYS) return 0;
    int a = TK_CATEGORY[category].keys[key];
    if (a < 0) return 0;
    const TkArt* t = &TK_CATEGORY[category].arts[a];
    return t->gesture || (t->flags & TK_STRETCHY) ? 1 : 0;
}
static inline unsigned ui_kind(int category, int key) {
    if (category < 0 || category >= TK_CATEGORIES || key < 0 || key >= TK_KEYS) return UI_NONE;
    int a = TK_CATEGORY[category].keys[key];
    if (a < 0) return UI_NONE;
    const TkArt* t = &TK_CATEGORY[category].arts[a];
    if (t->gesture) return UI_GESTURE;
    if (t->flags & TK_REVERSE) return UI_BACK;
    if (t->flags & TK_HELD) return UI_HELD;
    if (t->damp) return UI_MUTED;
    for (const char* n = TK_ART_NAMES[category][a]; *n; ++n)             // a muted stroke recorded as such
        if ((n[0] == 'M' && n[1] == 'U' && n[2] == 'T' && n[3] == 'E') || (n[0] == 'D' && n[1] == 'A' && n[2] == 'M' && n[3] == 'P'))
            return UI_MUTED;
    if (t->cents) return UI_PITCHED;
    return UI_STRIKE;
}
// a kind's tint on the keyboard, unlit and lit
static const unsigned UI_TINT[7] = {OP1F_COLOUR(0x2C, 0x28, 0x23), OP1F_COLOUR(0x9C, 0x84, 0x62), OP1F_COLOUR(0x6A, 0x58, 0x42),
                                    OP1F_COLOUR(0x8C, 0x7A, 0x52), OP1F_COLOUR(0x5E, 0x78, 0x6A), OP1F_COLOUR(0x8E, 0x4E, 0x30),
                                    OP1F_COLOUR(0xA8, 0x86, 0x48)};
static const unsigned UI_TINT_LIT[7] = {OP1F_COLOUR(0x2C, 0x28, 0x23), OP1F_COLOUR(0xF4, 0xE6, 0xC4), OP1F_COLOUR(0xD8, 0xC4, 0x9C),
                                        OP1F_COLOUR(0xEE, 0xD8, 0x9A), OP1F_COLOUR(0xB8, 0xDC, 0xC8), OP1F_COLOUR(0xF0, 0x9A, 0x6C),
                                        OP1F_COLOUR(0xFA, 0xD6, 0x84)};

// ---------------------------------------------------------------- text, numbers, shapes

static inline unsigned ui_put(char* out, unsigned at, const char* text) {
    while (*text) out[at++] = *text++;
    out[at] = 0;
    return at;
}

static inline unsigned ui_number(char* out, unsigned at, unsigned n) {
    static const unsigned tens[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u};
    unsigned started = 0;
    for (unsigned i = 0; i < 10u; ++i) {
        unsigned digit = 0;
        while (n >= tens[i]) { n -= tens[i]; ++digit; }
        if (digit || started || i == 9u) { out[at++] = (char)('0' + digit); started = 1; }
    }
    out[at] = 0;
    return at;
}

static inline unsigned ui_signed(char* out, unsigned at, int n) {
    at = ui_put(out, at, n > 0 ? "+" : n < 0 ? "-" : "");
    return ui_number(out, at, (unsigned)(n < 0 ? -n : n));
}

static inline int ui_width(const char* text, int scale) {
    int n = 0;
    while (text[n]) ++n;
    return n ? (6 * n - 1) * scale : 0;
}
static inline void ui_text(void* c, int x, int y, const char* t, unsigned colour, int scale) { op1f_paint_text(c, x, y, t, colour, scale); }
static inline void ui_right(void* c, int x, int y, const char* t, unsigned colour, int scale) { ui_text(c, x - ui_width(t, scale), y, t, colour, scale); }
static inline void ui_box(void* c, int x, int y, int w, int h, unsigned colour) { op1f_paint_box(c, x, y, w, h, colour); }

static inline unsigned ui_hash(const char* t, unsigned h) {
    while (*t) h = (h ^ (unsigned char)*t++) * 16777619u;
    return h;
}
static inline unsigned ui_mix(unsigned h, unsigned v) { return (h ^ v) * 16777619u; }

// A filled disc, row by row (no square root: the half width shrinks as the row moves out).
static inline void ui_disc(void* c, int cx, int cy, int r, unsigned colour) {
    int half = r;
    for (int dy = 0; dy <= r; ++dy) {
        while (half > 0 && half * half + dy * dy > r * r) --half;
        ui_box(c, cx - half, cy - dy, 2 * half + 1, 1, colour);
        if (dy) ui_box(c, cx - half, cy + dy, 2 * half + 1, 1, colour);
    }
}
// A filled ellipse: rx across, ry up and down (rows by the disc's rule, scaled).
static inline void ui_oval(void* c, int cx, int cy, int rx, int ry, unsigned colour) {
    for (int dy = -ry; dy <= ry; ++dy) {
        int half = rx;
        while (half > 0 && half * half * ry * ry + dy * dy * rx * rx > rx * rx * ry * ry) --half;
        ui_box(c, cx - half, cy + dy, 2 * half + 1, 1, colour);
    }
}

static inline int ui_category(const TkView* v) {
    int c = v->value[TK_V_SOURCE];
    return c < 0 ? 0 : c >= TK_CATEGORIES ? TK_CATEGORIES - 1 : c;
}

// ---------------------------------------------------------------- the elements

enum { UI_HEAD_H = 50, UI_MID_Y = 50, UI_ART_X = 14, UI_ART_Y = 54, UI_ART = 90, UI_TEXT_X = 118, UI_TRACE_Y = 98,
       UI_KEYS_Y = 116, UI_STATUS_Y = 150, UI_COLS_Y = 168 };

static inline unsigned ui_head_hash(const TkView* v) {
    return (unsigned)ui_category(v) | (unsigned)v->value[TK_V_MODE] << 4 | (unsigned)v->value[TK_V_REVERSE] << 6;
}

static inline void ui_head(void* c, const TkView* v) {
    int cat = ui_category(v);
    ui_box(c, 0, 0, UI_W, UI_HEAD_H, UI_CASE);
    ui_box(c, 0, UI_HEAD_H - 2, UI_W, 2, UI_LINE);
    ui_text(c, 14, 5, "TRINKET", UI_BRASS, 2);
    for (int i = 0; i < TK_CATEGORIES; ++i)                                  // the category's place among the eight
        ui_box(c, 112 + 11 * i, 8, 8, 8, i == cat ? UI_BRASS : UI_LINE);
    ui_text(c, 14, 20, TK_CATEGORY_NAME[cat], UI_CREAM, 4);
    int human = v->value[TK_V_MODE] == TK_HUMAN;
    const char* mode = human ? "HUMAN" : "LOCKED";
    int w = ui_width(mode, 2) + 14;
    ui_box(c, 466 - w, 5, w, 19, human ? UI_BRASS : UI_WOOD_DARK);
    ui_text(c, 466 - w + 7, 8, mode, human ? UI_CASE : UI_CREAM, 2);
    ui_box(c, 466 - w - 14, 10, 9, 9, UI_CAP[1]);                            // the tan knob's click switches it
    if (v->value[TK_V_REVERSE]) {
        w = ui_width("REVERSE", 2) + 14;
        ui_box(c, 466 - w, 27, w, 19, UI_RUST);
        ui_text(c, 466 - w + 7, 30, "REVERSE", UI_CREAM, 2);
    }
}

// The category's instrument, drawn in brass, cream and wood on a dark panel.
static inline void ui_art(void* c, const TkView* v) {
    int x = UI_ART_X, y = UI_ART_Y, cat = ui_category(v);
    ui_box(c, x - 2, y - 2, UI_ART + 4, UI_ART + 4, UI_LINE);
    ui_box(c, x, y, UI_ART, UI_ART, UI_DEEP);
    int cx = x + UI_ART / 2;
    if (cat == 0) {                                     // CHIME: a bar of rods, longest to shortest
        ui_box(c, x + 10, y + 12, 70, 6, UI_BRASS);
        ui_box(c, cx - 1, y + 6, 3, 7, UI_BRASS_DIM);
        for (int i = 0; i < 9; ++i) ui_box(c, x + 14 + 7 * i, y + 18, 3, 58 - 5 * i, i & 1 ? UI_CREAM_DIM : UI_CREAM);
    } else if (cat == 1) {                              // BLOCK: a woodblock and its stick
        ui_box(c, x + 12, y + 34, 58, 30, UI_WOOD);
        ui_box(c, x + 14, y + 32, 54, 2, UI_WOOD_LIGHT);
        ui_box(c, x + 18, y + 46, 46, 4, UI_WOOD_DARK);
        for (int i = 0; i < 10; ++i) ui_box(c, x + 50 + 3 * i, y + 30 - 2 * i, 4, 4, UI_CREAM_DIM);
        ui_disc(c, x + 49, y + 31, 3, UI_CREAM);
    } else if (cat == 2) {                              // BELL: a cowbell, its mouth below
        for (int r = 0; r < 44; ++r) {
            int half = 12 + (r * 14 >> 5);
            ui_box(c, cx - half, y + 20 + r, 2 * half, 1, r < 40 ? UI_BRASS : UI_BRASS_DIM);
        }
        ui_box(c, cx - 4, y + 10, 8, 10, UI_BRASS_DIM);
        ui_box(c, cx - 26, y + 64, 52, 4, UI_DEEP);
        ui_box(c, cx - 8, y + 28, 4, 28, UI_CREAM_DIM);
    } else if (cat == 3) {                              // SHAKE: an egg shaker, its seeds
        ui_oval(c, cx, y + 46, 22, 30, UI_CREAM);
        ui_oval(c, cx, y + 46, 18, 26, UI_SKIN);
        for (int i = 0; i < 7; ++i) ui_box(c, cx - 10 + 4 * i, y + 38 + (i * 5 & 15), 3, 3, UI_WOOD);
        ui_box(c, cx - 22, y + 44, 44, 3, UI_BRASS_DIM);
    } else if (cat == 4) {                              // SCRAPE: a guiro, its ridges and the scraper
        ui_oval(c, cx, y + 48, 38, 16, UI_WOOD);
        for (int i = 0; i < 11; ++i) ui_box(c, x + 18 + 5 * i, y + 38, 2, 20, UI_WOOD_DARK);
        for (int i = 0; i < 12; ++i) ui_box(c, x + 14 + 5 * i, y + 22 - (i >> 2), 6, 3, UI_CREAM_DIM);
    } else if (cat == 5) {                              // JINGLE: a tambourine, its jingles round the frame
        ui_disc(c, cx, y + 45, 34, UI_BRASS_DIM);
        ui_disc(c, cx, y + 45, 28, UI_SKIN);
        static const signed char at[8][2] = {{0, -31}, {22, -22}, {31, 0}, {22, 22}, {0, 31}, {-22, 22}, {-31, 0}, {-22, -22}};
        for (int i = 0; i < 8; ++i) ui_disc(c, cx + at[i][0], y + 45 + at[i][1], 5, UI_BRASS);
    } else if (cat == 6) {                              // SKIN: a conga, its head and hoops
        for (int r = 0; r < 58; ++r) {
            int d = r - 18, half = 19 - ((d * d) >> 8);
            ui_box(c, cx - half, y + 24 + r, 2 * half, 1, UI_WOOD);
        }
        ui_oval(c, cx, y + 22, 20, 6, UI_SKIN);
        ui_box(c, cx - 21, y + 27, 42, 3, UI_BRASS);
        ui_box(c, cx - 17, y + 74, 34, 3, UI_BRASS);
        ui_box(c, cx - 2, y + 30, 3, 44, UI_WOOD_DARK);
    } else {                                            // JUNK: a crate and a pipe
        ui_box(c, x + 10, y + 40, 50, 36, UI_WOOD);
        for (int i = 0; i < 3; ++i) ui_box(c, x + 10, y + 42 + 12 * i, 50, 2, UI_WOOD_DARK);
        ui_box(c, x + 10, y + 40, 4, 36, UI_WOOD_LIGHT);
        ui_box(c, x + 56, y + 40, 4, 36, UI_WOOD_LIGHT);
        ui_box(c, x + 66, y + 14, 10, 62, UI_CREAM_DIM);
        ui_box(c, x + 66, y + 14, 3, 62, UI_CREAM);
        ui_box(c, x + 64, y + 12, 14, 4, UI_BRASS_DIM);
    }
}

// What the key last struck plays, or the category's contents before a key is struck.
static inline unsigned ui_words_of(const TkView* v, char* one, char* two) {
    int cat = ui_category(v);
    unsigned stretch = (unsigned)(v->value[TK_V_STRETCH] < 50 ? 50 : v->value[TK_V_STRETCH]);
    if (v->flash) {                                       // the tan knob's click, said large for a moment
        ui_put(one, 0, v->flash == 2u ? "HUMAN" : "LOCKED");
        ui_put(two, 0, v->flash == 2u ? "NEW TAKE, SLIGHT DRIFT" : "THE SAME TAKE EVERY HIT");
    } else if (v->key < 0 || TK_CATEGORY[cat].keys[v->key] < 0) {
        ui_put(one, 0, UI_SUBTITLE[cat]);
        ui_put(two, 0, "PLAY A KEY  HOLD HELP: KEYS");
    } else {
        ui_put(one, 0, TK_ART_NAMES[cat][TK_CATEGORY[cat].keys[v->key]]);
        unsigned at = ui_number(two, 0, (unsigned)v->key + 1u);
        at = ui_put(two, ui_put(two, at, " "), UI_NOTE[v->key]);
        at = ui_put(two, ui_put(two, at, "  "), UI_KIND[ui_kind(cat, v->key)]);
        if (ui_stretches(cat, v->key)) ui_put(two, ui_number(two, ui_put(two, at, "  STRETCH "), stretch), "%");
        else ui_put(two, at, "  NO STRETCH");
    }
    return ui_hash(two, ui_hash(one, 7u + v->flash));
}

static inline void ui_words(void* c, const TkView* v) {
    char one[40], two[48];
    ui_words_of(v, one, two);
    ui_box(c, UI_TEXT_X, UI_MID_Y, UI_W - UI_TEXT_X, UI_TRACE_Y - UI_MID_Y - 2, UI_CASE);
    int scale = ui_width(one, 3) <= 466 - UI_TEXT_X ? 3 : 2;
    ui_text(c, UI_TEXT_X + 4, UI_MID_Y + 6, one, UI_CREAM, scale);
    ui_text(c, UI_TEXT_X + 4, UI_MID_Y + 32, two, UI_CREAM_DIM, 2);
}

// The sound's level over the last few seconds: a column a frame, newest at the right.
static inline void ui_trace(void* c, const TkView* v) {
    ui_box(c, UI_TEXT_X, UI_TRACE_Y - 2, UI_W - UI_TEXT_X - 14, 16, UI_CASE);
    for (int i = 0; i < UI_TRACE; ++i) {
        int h = (int)v->trace[i];
        if (h > 0) ui_box(c, UI_TEXT_X + 4 + 4 * i, UI_TRACE_Y + 12 - h, 3, h, i >= UI_TRACE - 3 ? UI_CREAM : UI_BRASS_DIM);
        else ui_box(c, UI_TEXT_X + 4 + 4 * i, UI_TRACE_Y + 11, 3, 1, UI_LINE);
    }
}

// The keyboard: the drum's 24 keys as the unit lays them out (F to E twice), each tinted by kind, lit while it sounds,
// the last struck marked.
static inline int ui_white_of(int key, int* black) {          // a key's place: its white key, or the one it sits after
    static const signed char place[TK_KEYS] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 7, 7, 8, 8, 9, 9, 10, 11, 11, 12, 12, 13};
    static const unsigned char is_black[TK_KEYS] = {0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0};
    *black = is_black[key];
    return place[key];
}
static inline void ui_keys(void* c, const TkView* v) {
    int cat = ui_category(v), x0 = UI_TEXT_X + 4, pitch = 24;
    ui_box(c, UI_TEXT_X, UI_KEYS_Y - 2, UI_W - UI_TEXT_X - 14, 34, UI_CASE);
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < TK_KEYS; ++k) {
            int black, wkey = ui_white_of(k, &black);
            if (black != pass) continue;
            unsigned kind = ui_kind(cat, k), lit = v->lit[k];
            unsigned colour = lit ? UI_TINT_LIT[kind] : UI_TINT[kind];
            int x = black ? x0 + pitch * wkey + pitch - 7 : x0 + pitch * wkey, w = black ? 14 : pitch - 2, h = black ? 18 : 30;
            ui_box(c, x, UI_KEYS_Y, w, h, black ? UI_CASE : UI_DEEP);
            ui_box(c, x + 1, UI_KEYS_Y, w - 2, h - 1, colour);
            if (lit >= 2u) ui_box(c, x + 1, UI_KEYS_Y, w - 2, 3, UI_CREAM);
            if (k == v->key) ui_box(c, x + 3, UI_KEYS_Y + h - 6, w - 6, 3, UI_CASE);
        }
}

static inline unsigned ui_status_of(const TkView* v, char* line, unsigned* colour) {
    *colour = UI_CREAM_DIM;
    unsigned at;
    if (v->off) { ui_put(line, 0, "SWITCHED OFF: TOO SLOW"); *colour = UI_RUST; }
    else if (v->refused) { ui_put(line, 0, "NO MEMORY: SILENT (HELP 8)"); *colour = UI_RUST; }
    else if (v->waiting) ui_put(line, 0, "WAITING FOR MEMORY");
    else if (v->bad) { ui_put(line, 0, "FILES MISSING: SEE README"); *colour = UI_RUST; }
    else if (v->loading >= 0) {
        at = ui_put(line, ui_put(line, 0, "LOADING "), TK_CATEGORY_NAME[v->loading]);
        at = ui_number(line, ui_put(line, at, " "), v->percent);
        ui_put(line, at, "%");
        *colour = UI_BRASS;
    } else if (v->shift) ui_put(line, 0, "SHIFT: SECOND VALUES");
    else ui_put(line, 0, "TAN CLICK: LOCKED / HUMAN");
    return ui_hash(line, *colour);
}

static inline void ui_status(void* c, const TkView* v) {
    char line[64];
    unsigned colour;
    ui_status_of(v, line, &colour);
    ui_box(c, 0, UI_STATUS_Y, UI_W, UI_COLS_Y - UI_STATUS_Y, UI_CASE);
    if (v->loading >= 0 && !v->bad && !v->waiting && !v->refused) {             // the load's progress under the words
        ui_box(c, 14, UI_STATUS_Y + 15, 452, 1, UI_LINE);
        ui_box(c, 14, UI_STATUS_Y + 15, (int)((v->percent * 1157u) >> 8), 1, UI_BRASS);
    }
    int scale = ui_width(line, 2) <= 452 ? 2 : 1;
    ui_text(c, 14, UI_STATUS_Y + (scale == 2 ? 1 : 4), line, colour, scale);
}

static inline int ui_fill(int n) {                                     // 0 to 100 as 0 to 102 pixels
    n = n < 0 ? 0 : n > 100 ? 100 : n;
    int f = n + (n >> 1) - (n >> 4) - (n >> 6);
    return f > 102 ? 102 : f;
}

// The column's contents for knob `knob` (with shift held, its second value). Answers its hash; paints when `c` is given.
static inline unsigned ui_column_of(const TkView* v, unsigned knob, void* c) {
    unsigned second = v->shift ? 1u : 0u, i = knob + 4u * second;           // TK_V_ order: the knobs, then with shift
    static const unsigned index[8] = {TK_V_SOURCE, TK_V_PITCH, TK_V_DAMP, TK_V_AGE, TK_V_STRETCH, TK_V_ATTACK,
                                      TK_V_DYNAMICS, TK_V_SPACE};
    int value = v->value[index[i]];
    char text[16];
    int words = 0, fill = 0, dim = 0;
    if (i == 0u) {
        ui_put(text, 0, TK_CATEGORY_NAME[ui_category(v)]);
        words = 1;
        fill = ui_category(v) * 14 + 4;
    } else if (i == 1u) {                               // whole semitones (pack 4): a detent each
        int semis = TK_SEMI_OF[value < 0 ? 0 : value > 100 ? 100 : value];
        unsigned at = ui_put(text, 0, semis > 0 ? "+" : semis < 0 ? "-" : "");
        at = ui_number(text, at, (unsigned)(semis < 0 ? -semis : semis));
        ui_put(text, at, " ST");
        words = 1;
        fill = ui_fill(value);
    } else if (i == 4u) {                               // STRETCH, dim when the last key struck does not stretch
        ui_put(text, ui_number(text, 0, (unsigned)(value < 50 ? 50 : value)), "%");
        fill = ui_fill(((value - 50) * 43) >> 6);         // 50 to 200 as 0 to 100
        dim = v->key >= 0 && !ui_stretches(ui_category(v), v->key);
    } else {
        ui_number(text, 0, (unsigned)(value < 0 ? 0 : value));
        fill = ui_fill(value);
    }
    unsigned h = ui_hash(text, ui_hash(UI_NAME[second][knob], knob * 131u)) ^ (unsigned)fill << 20 ^ (unsigned)dim << 30;
    if (!c) return h;
    int x = 6 + 118 * (int)knob;
    ui_box(c, x, UI_COLS_Y, 114, UI_H - UI_COLS_Y, UI_DEEP);
    ui_box(c, x, UI_COLS_Y, 114, 3, UI_METER[knob]);
    const char* name = UI_NAME[second][knob];
    int small = ui_width(name, 2) > 108;
    ui_text(c, x + 4, UI_COLS_Y + (small ? 10 : 8), name, UI_METER[knob], small ? 1 : 2);
    ui_text(c, x + 6, UI_COLS_Y + (words ? 29 : 26), text, dim ? UI_FAINT : UI_CREAM, words ? 2 : 3);
    ui_box(c, x + 6, UI_H - 6, 102, 3, UI_LINE);
    if (fill > 0) ui_box(c, x + 6, UI_H - 6, fill, 3, UI_METER[knob]);
    return h;
}

// ---------------------------------------------------------------- the factory sounds' list and the Help sheet

static inline unsigned ui_sound_at(const TkView* v) { return v->sound_at < (unsigned)TK_SOUNDS ? v->sound_at : 0u; }

static inline void ui_sounds(void* c, const TkView* v) {
    ui_box(c, 0, 0, UI_W, UI_H, UI_CASE);
    ui_text(c, 14, 8, "FACTORY SOUNDS", UI_CREAM, 3);
    ui_box(c, 14, 34, 452, 1, UI_LINE);
    unsigned at = ui_sound_at(v);
    for (unsigned i = 0; i < (unsigned)TK_SOUNDS; ++i) {
        int col = i < 7u ? 0 : 1, row = col ? (int)i - 7 : (int)i;
        int x = 14 + 230 * col, y = 42 + 22 * row;
        if (i == at) ui_box(c, x - 4, y - 3, 222, 20, UI_BRASS);
        ui_text(c, x, y, TK_SOUND[i].name, i == at ? UI_CASE : UI_CREAM, 2);
    }
    ui_text(c, 14, 206, "BLUE: CHOOSE  ORANGE: SET  ELSE: BACK", UI_CREAM_DIM, 2);
}

static inline void ui_lines(void* c, const char* const* lines, int n, int y, int step) {
    for (int i = 0; i < n; ++i) ui_text(c, 14, y + step * i, lines[i], lines[i][0] == ' ' ? UI_CREAM_DIM : UI_CREAM, 2);
}

static inline unsigned ui_thousands(unsigned n) {      // rounded
    unsigned k = 0;
    n += 500u;
    while (n >= 1000u && k < 999u) { n -= 1000u; ++k; }
    return k;
}

static inline void ui_diagnostics(void* c, const TkView* v) {
    char line[56];
    static const char* const kind[2] = {"PLAYING   AVG ", "NEW NOTE  AVG "};
    for (unsigned i = 0; i < 2u; ++i) {
        unsigned at = ui_number(line, ui_put(line, 0, kind[i]), ui_thousands(v->mean[i]));
        ui_put(line, ui_number(line, ui_put(line, at, "K  MOST "), ui_thousands(v->worst[i])), "K");
        ui_text(c, 14, 44 + 20 * (int)i, line, UI_CREAM, 2);
    }
    unsigned at = ui_number(line, ui_put(line, 0, "OVER: "), v->over[0]);
    at = ui_number(line, ui_put(line, at, " OF "), v->blocks[0]);
    at = ui_number(line, ui_put(line, at, ", "), v->over[1]);
    ui_number(line, ui_put(line, at, " OF "), v->blocks[1]);
    ui_text(c, 14, 84, line, UI_CREAM, 2);
    at = ui_put(line, 0, "LAST LOAD ");
    at = ui_number(line, at, v->load_ms);
    ui_number(line, ui_put(line, at, " MS  LOADS "), v->loads);
    ui_text(c, 14, 108, line, UI_CREAM, 2);
    at = ui_number(line, ui_put(line, 0, v->refused ? "REFUSED " : v->waiting ? "WAITING " : "SAMPLES "), v->used_kb);
    ui_put(line, ui_number(line, ui_put(line, at, " KB OF "), v->ask >> 10), " KB");
    ui_text(c, 14, 128, line, UI_CREAM, 2);
    ui_put(line, ui_number(line, ui_put(line, 0, "VOICE MEMORY "), v->voice_bytes), " B X 8");
    ui_text(c, 14, 148, line, UI_CREAM_DIM, 2);
    ui_put(line, ui_number(line, ui_put(line, 0, "BUDGET A VOICE "), v->budget), "  ORANGE: CLEAR");
    ui_text(c, 14, 176, line, UI_CREAM_DIM, 2);
}

// One page of a category's keys: twelve, in two columns, each tinted by kind.
static inline void ui_key_page(void* c, const TkView* v, int first) {
    int cat = ui_category(v);
    for (int k = first; k < first + 12; ++k) {
        int col = k - first >= 6 ? 1 : 0, row = k - first - 6 * col;
        char line[32];
        unsigned at = ui_number(line, 0, (unsigned)k + 1u);
        at = ui_put(line, at, k + 1 < 10 ? "  " : " ");
        int a = TK_CATEGORY[cat].keys[k];
        ui_put(line, at, a < 0 ? "-" : TK_ART_NAMES[cat][a]);
        unsigned kind = ui_kind(cat, k);
        ui_text(c, 14 + 232 * col, 44 + 22 * row, line, kind == UI_STRIKE || kind == UI_NONE ? UI_CREAM : UI_TINT_LIT[kind], 2);
    }
    static const unsigned kinds[5] = {UI_MUTED, UI_PITCHED, UI_HELD, UI_BACK, UI_GESTURE};
    static const char* const words[5] = {"MUTED", "TUNED", "ROLL", "BACK", "GESTURE"};
    int x = 14;
    for (int i = 0; i < 5; ++i) {
        ui_text(c, x, 180, words[i], UI_TINT_LIT[kinds[i]], 2);
        x += ui_width(words[i], 2) + 14;
    }
}

static inline void ui_help(void* c, const TkView* v) {
    static const char* const title[UI_HELP_PAGES] = {"CONTROLS", "KEYS 1-12", "KEYS 13-24", "PLAYING", "THE SOUND",
                                                     "FACTORY SOUNDS", "LOADING", "DIAGNOSTICS"};
    unsigned page = v->help_page < UI_HELP_PAGES ? v->help_page : 0u;
    char line[24];
    ui_box(c, 0, 0, UI_W, UI_H, UI_DEEP);
    char head[40];
    unsigned at = ui_put(head, 0, title[page]);
    if (page == 1u || page == 2u) ui_put(head, ui_put(head, at, ": "), TK_CATEGORY_NAME[ui_category(v)]);
    ui_text(c, 14, 8, head, UI_CREAM, 3);
    at = ui_number(line, 0, page + 1u);
    ui_put(line, at, "/8");
    ui_right(c, 466, 8, line, UI_CREAM_DIM, 2);
    ui_box(c, 14, 34, 452, 1, UI_LINE);
    if (page == 0u) {
        static const char* const abbr[2][4] = {{"SOURCE", "PITCH", "DAMP", "AGE"}, {"STRETCH", "ATTACK", "DYNAM.", "SPACE"}};
        for (int k = 0; k < 4; ++k) ui_box(c, 110 + 92 * k, 44, 10, 10, UI_CAP[k]);
        ui_text(c, 14, 62, "KNOBS", UI_CREAM_DIM, 2);
        ui_text(c, 14, 84, "SHIFT", UI_CREAM_DIM, 2);
        for (int p = 0; p < 2; ++p)
            for (int k = 0; k < 4; ++k) ui_text(c, 110 + 92 * k, 62 + 22 * p, abbr[p][k], UI_CREAM, 2);
        static const char* const lines[4] = {"CLICK: BLUE NEXT CATEGORY (SHIFT:", " BACK)  TAN LOCKED/HUMAN  WHITE",
                                             " REVERSE  ORANGE FACTORY SOUNDS", " KNOB CLICKS ONLY; T1-T4 AS EVER"};
        ui_lines(c, lines, 4, 112, 20);
    } else if (page == 1u) ui_key_page(c, v, 0);
    else if (page == 2u) ui_key_page(c, v, 12);
    else if (page == 3u) {
        static const char* const lines[8] = {"TAN CLICK: LOCKED OR HUMAN", "LOCKED  THE SAME TAKE EVERY HIT",
                                             "HUMAN   A NEW TAKE EACH HIT, WITH", " SLIGHT PITCH, LEVEL, TIME DRIFT",
                                             "STRETCH 50-200%: SPEED, AS TAPE:", " 200% HALF SPEED, AN OCTAVE DOWN",
                                             " ROLLS AND GESTURES; NOT STRIKES", "A TAP PLAYS IT ALL; DAMP SHORTENS"};
        ui_lines(c, lines, 8, 44, 20);
    } else if (page == 4u) {
        static const char* const lines[8] = {"DAMP     SHORTER, PER CATEGORY:", " WOOD AND SKIN DARKEN, METAL CHOKES",
                                             "AGE      0 THE RECORDING; 25 WARM;", " 50 DUSTY SAMPLER; 75 CRATE-DUG;",
                                             " 100 GRITTY. NO NOISE ADDED", "ATTACK   50 AS RECORDED; LESS SOFTER",
                                             "DYNAMICS 50 AS PLAYED; 0 FLAT", "SPACE    A SMALL ROOM, STEREO"};
        ui_lines(c, lines, 8, 44, 20);
    } else if (page == 5u) {
        static const char* const lines[8] = {"CLICK ORANGE: THE LIST", "TURN BLUE: CHOOSE ONE",
                                             "CLICK ORANGE: SET IT ON THIS SOUND", "ANY OTHER CLICK: BACK, UNCHANGED",
                                             "PRISTINE: THIS CATEGORY, ALL", " VALUES AT THEIR START",
                                             "SAVE THE DRUM SOUND TO KEEP IT:", " ALL TEN VALUES GO WITH IT"};
        ui_lines(c, lines, 8, 44, 20);
    } else if (page == 6u) {
        static const char* const lines[8] = {"ONE CATEGORY IN MEMORY AT ONCE", "ANOTHER LOADS IN ABOUT 1-2 S:",
                                             " ITS NOTES WAIT; THE OLD ONE'S", " NOTES FADE IN A BLOCK, NO CLICK",
                                             "TWO DRUM SOUNDS, TWO CATEGORIES:", " THE ONE ON SCREEN (OR PLAYED) WINS",
                                             "NEEDS BASE 65 OR LATER", "FILES: THE TRINKET FOLDER"};
        ui_lines(c, lines, 8, 44, 20);
    } else ui_diagnostics(c, v);
    ui_text(c, 14, 206, "TURN DARK BLUE: PAGE  LET GO: BACK", UI_CREAM_DIM, 2);
}

// ---------------------------------------------------------------- the painter

struct TkPainted {
    unsigned valid;                     // 0: paint everything
    unsigned head, art, words, trace, keys, status, over;
    unsigned column[4];
};

static inline unsigned ui_trace_hash(const TkView* v) {
    unsigned h = 3u;
    for (int i = 0; i < UI_TRACE; ++i) h = ui_mix(h, v->trace[i]);
    return h;
}
static inline unsigned ui_keys_hash(const TkView* v) {
    unsigned h = ui_mix(5u, (unsigned)ui_category(v)) ^ (unsigned)(v->key + 1) << 24;
    for (int k = 0; k < TK_KEYS; ++k) h = ui_mix(h, v->lit[k]);
    return h;
}

// Paints what differs from what `p` says the canvas shows (everything when `held` is 0), and records it. Answers how
// many elements it painted (the computer's test counts them).
static inline unsigned tk_paint(void* c, const TkView* v, TkPainted* p, unsigned held) {
    unsigned painted = 0;
    if (!held) p->valid = 0;
    if (v->help || v->sounds) {
        unsigned key = v->help ? 1u | v->help_page << 1 | (unsigned)ui_category(v) << 5 |
                                     (v->help_page == (unsigned)UI_DIAGNOSTICS ? (v->blocks[0] * 3u + v->blocks[1] + v->loads * 7u + v->load_ms) << 9 : 0u)
                               : 2u | ui_sound_at(v) << 2 | 0x80000000u;
        if (!p->valid || p->over != key) {
            if (v->help) ui_help(c, v);
            else ui_sounds(c, v);
            p->over = key;
            p->valid = 1;
            ++painted;
        }
        return painted;
    }
    if (p->valid && p->over) p->valid = 0;               // Help or the list was over this picture
    p->over = 0;
    unsigned whole = !p->valid;
    if (whole) { ui_box(c, 0, UI_MID_Y, UI_W, UI_STATUS_Y - UI_MID_Y, UI_CASE); ++painted; }
    unsigned h = ui_head_hash(v);
    if (whole || p->head != h) { ui_head(c, v); p->head = h; ++painted; }
    h = (unsigned)ui_category(v) + 1u;
    if (whole || p->art != h) { ui_art(c, v); p->art = h; ++painted; }
    char one[40], two[48];
    h = ui_words_of(v, one, two);
    if (whole || p->words != h) { ui_words(c, v); p->words = h; ++painted; }
    h = ui_trace_hash(v);
    if (whole || p->trace != h) { ui_trace(c, v); p->trace = h; ++painted; }
    h = ui_keys_hash(v);
    if (whole || p->keys != h) { ui_keys(c, v); p->keys = h; ++painted; }
    {
        char line[64];
        unsigned colour, s = ui_status_of(v, line, &colour) ^ v->percent << 24;
        if (whole || p->status != s) { ui_status(c, v); p->status = s; ++painted; }
    }
    for (unsigned k = 0; k < 4u; ++k) {
        unsigned hk = ui_column_of(v, k, 0);
        if (whole || p->column[k] != hk) { ui_column_of(v, k, c); p->column[k] = hk; ++painted; }
    }
    p->valid = 1;
    return painted;
}

// A voice's gain (Q14) as a key's light: 0 dark, 1 to 3 by about 12 dB a step.
static inline unsigned tk_light_of(unsigned level) { return level > 4096u ? 3u : level > 1024u ? 2u : level > 64u ? 1u : 0u; }
// The summed gain (Q14) as a column of the trace, 0 to 12 pixels, about 2 to 6 dB a pixel above -48 dB.
static inline unsigned tk_trace_of(unsigned level) {
    unsigned h = 0;
    static const unsigned step[12] = {64u, 96u, 128u, 256u, 384u, 512u, 1024u, 1536u, 2048u, 4096u, 6144u, 8192u};
    while (h < 12u && level > step[h]) ++h;
    return h;
}

#endif
