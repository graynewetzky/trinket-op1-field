// TRINKET's approved dry sound, held: every key of every category rendered through the engine with AGE 0 under a
// spread of settings (LOCKED and HUMAN, DAMP, ATTACK, DYNAMICS, PITCH, SPACE, REVERSE, velocities, tempos), hashed per
// category (FNV-1a over the 16-bit output words). The approved values were computed with the phase 1 engine (tag
// trinket-phase1-audition, AGE 0 is unchanged since); a change to the engine that moves them changes the approved
// sound. Pack 2 changed two of them on purpose (CHIME 2950743150 to 2327876316, BLOCK 4174098276 to 1329660520):
// three recordings' digital dropouts bridged (CHIME's SWEEP DOWN, BLOCK's SLAPSTICK take 2, SCRAPE's WOOD SCRAPE, which
// this score lets go of before its bridge) and a cascade's six strikes all left to ring. Key by key, against pack 1,
// only the keys that play those recordings and the two cascades differ (STATUS.md). Pack 3 changed six more (CHIME,
// SHAKE, SCRAPE, JINGLE, SKIN, JUNK): rolls and sweeps play out whole when the key is let go; key by key against pack
// 2, only the 31 roll and sweep keys and SWEEP + CHIME (a sweep inside) differ. Pack 4 changed all eight: PITCH moves in
// whole semitones and the cents ratio is exact (it was 2.3% short), VARIATION is gone (LOCKED plays the first take,
// HUMAN a fixed amount). Key by key against pack 3, in the two sets at PITCH 0 in LOCKED, only the 11 keys whose
// articulation or step carries cents differ; the PITCH and HUMAN sets differ throughout. Keys that play nothing are left out: phase 1 held a voice silent for 100 ms on one while SPACE was up, which
// moved later notes to other voices (and their room tails with them); since phase 2 such a key holds no voice.
#ifndef TRINKET_FINGERPRINT_H
#define TRINKET_FINGERPRINT_H

#include "trinket_host.h"

static const unsigned TK_APPROVED_DRY[TK_CATEGORIES] = {549047840u, 4163089779u, 1446322755u, 450768643u, 1972308197u,
                                                      1961188984u, 1431120138u, 3225414910u};

static inline unsigned tk_fingerprint(int c) {
    static const int sets[6][8] = {      // mode, (unused since pack 4), damp, attack, dynamics, pitch, space, reverse
        {TK_LOCKED, 0, 0, 50, 50, 50, 0, 0},  {TK_LOCKED, 70, 40, 20, 80, 38, 0, 0}, {TK_HUMAN, 45, 0, 50, 50, 50, 0, 0},
        {TK_LOCKED, 30, 80, 90, 20, 62, 60, 0}, {TK_HUMAN, 100, 20, 50, 100, 50, 30, 1}, {TK_LOCKED, 0, 0, 0, 0, 50, 100, 1}};
    unsigned h = 2166136261u;
    for (int si = 0; si < 6; ++si) {
        Settings s;
        s.category = c; s.mode = sets[si][0]; s.damp = sets[si][2]; s.attack = sets[si][3];
        s.dynamics = sets[si][4]; s.pitch = sets[si][5]; s.space = sets[si][6]; s.reverse = sets[si][7];
        s.tempo = si & 1 ? 120 : 84; s.pan = 8 + 4 * si;
        Score sc;
        sc.tail = 0.6;
        for (int k = 0; k < TK_KEYS; ++k) {
            if (TK_CATEGORY[c].keys[k] < 0) continue;       // a key that plays nothing: not part of the sound
            Note n; n.t = 0.37 * k; n.len = (k % 3) ? 0.12 : 0.9; n.key = k; n.velocity = 30 + (k * 37 + si * 11) % 98; n.s = s;
            sc.notes.push_back(n);
        }
        share.rng = 0x51u + (unsigned)si;
        std::vector<double> y = render(sc);
        for (double v : y) {
            int q = (int)std::lround(v * 32768.0);
            h = (h ^ (unsigned)(q & 0xFFFF)) * 16777619u;
            h = (h ^ (unsigned)((q >> 16) & 0xFFFF)) * 16777619u;
        }
    }
    return h;
}

#endif
