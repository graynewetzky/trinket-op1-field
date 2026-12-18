# TRINKET manual

TRINKET v1.0.0 is a drum engine for the OP-1 Field with open-field. It plays eight categories of real acoustic and
found-object percussion across the drum's 24 keys. Install it first ([INSTALLATION.md](../INSTALLATION.md)), then
pick a drum sound that plays the drum sampler (any kit), press `shift` + `T1` and choose `trinket`.

The kit under the sound is not heard while it rides TRINKET, and the kit's own key settings (pitch, pan and so on) are
not used. Picking a kit again gives the drum sound back to the drum sampler.

## Playing

The keyboard plays the category's articulations. Holding Help shows every key's name (Help pages 2 and 3). The page
shows the key last struck, what it plays and its kind, and a keyboard whose keys are tinted by kind and lit while they
sound.

| Knob | Turn | With shift | Click |
| --- | --- | --- | --- |
| Dark blue | SOURCE: the category | STRETCH: 50 to 200 % | next category (shift: back) |
| Tan | PITCH: -12 to +12 semitones, one a detent | ATTACK | LOCKED / HUMAN |
| White | DAMP | DYNAMICS | REVERSE on / off |
| Orange | AGE | SPACE | factory sounds |

Only the knobs and their clicks are TRINKET's. T1 to T4, the keyboard and every other key work as ever.

**PITCH** moves in whole semitones: each detent is one semitone, from -12 to +12, and 0 is the recording's own pitch.
The page shows `-12 ST` to `+12 ST`. PITCH changes the speed with the pitch, as a sampler does.

**STRETCH** (shift + dark blue) is varispeed, from 50 % to 200 %: it plays a performance slower or faster, as a tape
or record does, so **its pitch changes with its length**. That is intended. 100 % plays it as recorded.

| STRETCH | Speed | Pitch |
| --- | --- | --- |
| 50 % | twice as fast | an octave up |
| 100 % | as recorded | as recorded |
| 150 % | two thirds | 7 semitones down |
| 200 % | half as fast | an octave down |

- **Recorded rolls, sweeps, scrapes and shakes:** the recording is read slower or faster. Its hits, rings and noise all
  move together, with nothing added or rebuilt.
- **Gestures** (cascades, flams, runs): the strikes move closer together or further apart, in time with the tempo, and
  each strike is read at the same speed. The gesture sounds like the whole performance sped up or slowed down.
- **Single strikes** are not changed: the page says `NO STRETCH` and dims the STRETCH column.

PITCH transposes on top of STRETCH, a semitone a detent: the two multiply. STRETCH 200 % with PITCH +12 plays a roll at
half speed at its own pitch. The key line shows whether STRETCH applies to the key last struck, for example
`13 F  ROLL  STRETCH 150%`. STRETCH changes the next note, not one already sounding.

**Playback modes** (click the tan knob; the page says which, large, for a moment):
- **LOCKED:** a key always plays the same take of its recording, with no random movement.
- **HUMAN:** each hit draws a new take, never the same one twice running, with a slight drift: up to ±9 cents,
  ±0.6 dB and 3 ms late. A gesture's later steps also move slightly in time.

**Try it:**
1. Pick JINGLE and tap key 13 (TAMB ROLL). Hold shift and turn the dark blue knob to 200 %, then tap again: the roll
   plays at half speed, an octave down. At 50 % it is twice as quick and an octave up.
2. Pick CHIME and tap key 20 (CASCADE DOWN) at 50, 100 and 200 %: the cascade speeds up or slows down as a whole.
3. Click the tan knob for HUMAN and tap JINGLE key 1 (TAMBOURINE) in time: each hit is a different take.

**Every key plays out whole.** A tap, or the shortest sequencer step, plays the complete strike, roll, sweep, scrape
or gesture: no articulation needs the key held. DAMP shortens them. The kit under the sound sets its keys' play
mode: in **group** mode, a new note of the group cuts the last one (the unit's choke), so pick TRINKET over a kit
whose keys are not grouped. When more than eight notes sound at once, the unit takes its oldest voice. Gestures follow
the tape's tempo. REVERSE plays every key backwards; DAMP shortens a reversed sound from its start.

Overlapping chimes ring together: a gesture's six strikes all sound to their end.

**The other values:**

| Value | What it does |
| --- | --- |
| DAMP | Shortens each category in its own way: wood and skins stop quickly and darken, metal is choked, shakers and scrapes tighten |
| AGE | A sampler of the records' era: compression, saturation, a lower sample rate (with its aliasing grit), fewer bits and a reconstruction filter, with amounts tuned for each category. 0 is the recording unchanged; 25 is warm; 50 a dusty sampler; 75 crate-dug; 100 gritty. No noise is added (DUST does that). Its level is made up, so it is not a volume knob |
| ATTACK | 50 is the recording; lower is softer; higher adds up to +6 dB on the first 12 ms |
| DYNAMICS | 50 is the recorded dynamics; 0 is flat; 100 doubles them |
| SPACE | A small stereo room for placing the percussion behind the drums |

**Factory sounds.** Click the orange knob for the list. Turn the dark blue knob to choose one, then click the orange
knob to set it on this drum sound; any other click leaves the sound unchanged. The base keeps bundled presets for
synth engines only, so TRINKET's are on its page.

| Sound | Category and settings |
| --- | --- |
| DUSTY TAMB | JINGLE, HUMAN, AGE 45, SPACE 20 |
| BACKBEAT TAMB | JINGLE, LOCKED, AGE 25, SPACE 10 |
| SHAKER HUMAN | SHAKE, HUMAN, AGE 30, SPACE 15 |
| CRUSHED SHAKER | SHAKE, HUMAN, AGE 80, DAMP 10 |
| CRATE CHIMES | CHIME, LOCKED, AGE 40, SPACE 45 |
| WOODBLOCK SOUL | BLOCK, HUMAN, AGE 50, SPACE 20 |
| TEMPLE DUST | BLOCK, AGE 70, DAMP 20, SPACE 30, PITCH -1 |
| COWBELL 77 | BELL, LOCKED, AGE 60, DAMP 15 |
| AGOGO HUMAN | BELL, HUMAN, AGE 35, SPACE 25 |
| GUIRO GRIT | SCRAPE, HUMAN, AGE 65 |
| CONGA DUST | SKIN, HUMAN, AGE 55, SPACE 20, DYNAMICS 60 |
| JUNKYARD | JUNK, HUMAN, AGE 75, SPACE 25 |
| PRISTINE | this category, every other value at its start |

**Keeping values.** The base saves all of TRINKET's values with the drum sound as its more values (base 65) and keeps them
across a restart. Save the drum sound to keep a setting on tape. An LFO can move the continuous values. What a note
plays (category, mode, reverse, stretch) always comes from the values as you set them, never from moved ones.

**Loading.** One category is in memory at a time. Another loads in about 1 to 2 s (an estimate; Help's DIAGNOSTICS
shows the measured time). While it loads, the page says `LOADING SKIN 45%`. Notes playing from the old category fade
within 1.5 ms, with no click, and the new category's notes are silent until it is whole. When two drum sounds ride
TRINKET with different categories, the one on screen wins; with neither on screen, the last one played wins.

## The keys

On the drum's keyboard, keys 1 to 24 run from F on the left. **(g)** marks a gesture and **(h)** a roll or sweep (all play out whole).

| Category | Keys |
| --- | --- |
| CHIME | 1 CHIME C; 2 CHIME C SHORT; 3 CHIME D; 4 CHIME D SHORT; 5 CHIME E; 6 CHIME E SHORT; 7 CHIME F#; 8 CHIME G#; 9 CHIME G# SHORT; 10 CHIME A#; 11 BELL TREE DOWN (h); 12 BELL TREE (h); 13 SWEEP DOWN (h); 14 SWEEP DOWN REV (h); 15 SWEEP UP (h); 16 SWEEP UP REV (h); 17 SWEEP FAST (h); 18 SWEEP FAST REV (h); 19 SHIMMER (h); 20 CASCADE DOWN (g); 21 CASCADE UP (g); 22 TWINKLE (g); 23 BELL TREE REV (h); 24 SWEEP + CHIME (g) |
| BLOCK | 1 WOOD HIGH; 2 WOOD HIGH MUTE; 3 WOOD LOW; 4 WOOD LOW MUTE; 5 CLAVES; 6 CLAVES 2; 7 STICKS; 8 LOG HIGH; 9 LOG HIGH MUTE; 10 LOG LOW; 11 LOG LOW MUTE; 12 WOOD HOLLOW; 13 SLAPSTICK; 14-18 TEMPLE 1-5; 19 WOOD PICCOLO; 20 WOOD DOUBLE (g); 21 CLAVES FLAM (g); 22 LOG PAIR (g); 23 WOOD TRIPLET (g); 24 TEMPLE RUN (g) |
| BELL | 1 COWBELL; 2 COWBELL MUTE; 3 COWBELL OPEN; 4 COW OPEN DAMP; 5 COW LOW; 6 COW LOW MUTE; 7 COW LOW DOUBLE; 8 AGOGO HIGH; 9 AGOGO HIGH DAMP; 10 AGOGO LOW; 11 AGOGO LOW DAMP; 12 OLD AGOGO; 13-15 HAND BELL 1-3; 16 OLD AGOGO 2; 17 COWBELL DOWN; 18 HAND BELL DAMP; 19 COWBELL UP; 20 AGOGO PAIR (g); 21 COWBELL FLAM (g); 22 AGOGO FIGURE (g); 23 COWBELL CHOKE (g); 24 — |
| SHAKE | 1 SHAKER; 2 SHAKER UP; 3 SHAKER DOWN; 4 SMALL UP; 5 SMALL DOWN; 6 TIGHT HIGH UP; 7 TIGHT HIGH DOWN; 8 TIGHT LOW UP; 9 TIGHT LOW DOWN; 10 SHAKER SLAP; 11 OLD SHAKE; 12 CABASA; 13 CABASA TWIST; 14 SHAKER BACK; 15 CABASA BACK; 16 —; 17 SHAKER ROLL (h); 18 SHAKER ROLL 2 (h); 19 —; 20 SHAKE 16THS (g); 21 SHAKE BURST (g); 22 SHAKE PICKUP (g); 23 CABASA BURST (g); 24 — |
| SCRAPE | 1 GUIRO SHORT; 2 GUIRO TAP; 3 GUIRO LONG; 4 GUIRO FAST; 5 GUIRO MED (h); 6 GUIRO SLOW (h); 7 GUIRO SWEEP; 8 VIBRASLAP; 9 VIBRASLAP DAMP; 10 RATCHET; 11 RATCHET FAST (h); 12 RATCHET SLOW (h); 13 METAL SCRAPE (h); 14 WOOD SCRAPE (h); 15 BELL SCRAPE (h); 16 GUIRO BACK; 17 VIBRASLAP BACK; 18 METAL BACK (h); 19 —; 20 GUIRO LONG-SHRT (g); 21 GUIRO CHA (g); 22 RATCHET DOUBLE (g); 23 SCRAPE + SLAP (g); 24 — |
| JINGLE | 1 TAMBOURINE; 2 TAMB MUTE; 3 TAMB OPEN; 4 TAMB 2; 5 TAMB BRIGHT; 6 TAMB UP; 7 TAMB DOWN; 8 TAMB SHAKE; 9 TAMB SHAKE 2; 10 SLEIGH; 11 SLEIGH MUTE; 12 OLD SLEIGH; 13 TAMB ROLL (h); 14 TAMB ROLL 2 (h); 15 OLD ROLL FAST (h); 16 OLD ROLL SLOW (h); 17 SLEIGH SHAKE (h); 18 SLEIGH SHAKE 2 (h); 19 TAMB BACK; 20 TAMB FLAM (g); 21 SHAKE + HIT (g); 22 TAMB 16THS (g); 23 SLEIGH BACK; 24 ROLL BACK (h) |
| SKIN | 1 CONGA; 2 CONGA MUTE; 3 QUINTO; 4 QUINTO MUTE; 5 TUMBA; 6 TUMBA MUTE; 7 BONGO HIGH; 8 BONGO LOW; 9 BONGO HIGH MUTE; 10 DARBUKA DOUM; 11 BONGO LOW MUTE; 12 DARBUKA TEK; 13 DARBUKA KA; 14 DARBUKA SLAP; 15 DARBUKA RIM; 16 FRAME MUTE; 17 FRAME DRUM; 18 SM FRAME MUTE; 19 SMALL FRAME; 20 CONGA FLOURISH (g); 21 BONGO ROLL (h); 22 TUMBAO (g); 23 BONGO LOW ROLL (h); 24 MARTILLO (g) |
| JUNK | 1 BRAKE DRUM; 2 BRAKE SOFT; 3 BRAKE 2; 4 BRAKE 2 DAMP; 5 BRAKE RING; 6 PIPE; 7 ANVIL; 8 ANVIL 2; 9 ANVIL DAMP; 10 ANVIL TAP; 11 CRATE SLAP; 12 CRATE; 13 CRATE KNOCK; 14 SPRING; 15 BOWED BRAKE (h); 16 BRAKE DOWN; 17 ANVIL UP; 18 BOWED BACK (h); 19 ANVIL BACK; 20 CRATE DOUBLE (g); 21 ANVIL DOUBLE (g); 22 BRAKE FLAM (g); 23 JUNK PAIR (g); 24 — |

## Help

Hold Help and turn the dark blue knob to move through the eight pages:

1. **CONTROLS:** the knobs and the clicks.
2. **KEYS 1-12** and 3. **KEYS 13-24:** the current category's keys, tinted by kind.
4. **PLAYING:** LOCKED, HUMAN and STRETCH, and one-shot playback.
5. **THE SOUND:** DAMP, AGE, ATTACK, DYNAMICS and SPACE.
6. **FACTORY SOUNDS:** how to set one.
7. **LOADING:** categories, memory and the files.
8. **DIAGNOSTICS:** cycles for each voice block (average, most and how many over 40,000), playing and on a note's
   first block. It also shows the last category's load time, the memory taken and the voice memory. While holding
   Help, a click of the orange knob clears the figures.
