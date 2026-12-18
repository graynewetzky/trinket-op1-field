# TRINKET

**Auxiliary percussion for dusty, sample-driven hip-hop, on the OP-1 Field.** TRINKET is a drum engine pack for
[open-field](https://github.com/LaP0573/open-field): eight categories of real acoustic and found-object percussion
across the drum's 24 keys, from 280 CC0 recordings, with a sampler-era AGE, tape-style STRETCH and 13 factory sounds.

![TRINKET's page, JINGLE](docs/pictures/play_jingle.png)

<!-- download -->
**Download:** [trinket-v1.0.0.zip](https://github.com/graynewetzky/trinket-op1-field/releases/download/v1.0.0/trinket-v1.0.0.zip), the complete installation with the pack, the 415-file
sample library and the docs. Or get [`trinket.pack`](https://github.com/graynewetzky/trinket-op1-field/releases/download/v1.0.0/trinket.pack) on its own.
[Release notes](https://github.com/graynewetzky/trinket-op1-field/releases/tag/v1.0.0).
<!-- /download -->

> **Unofficial, and at your own risk.** TRINKET is not made, endorsed or supported by Teenage Engineering. It needs
> open-field, which modifies your unit's firmware. Modifying firmware is risky and can void your warranty. Back up
> your tapes, sounds and packs first ([NOTICE.md](NOTICE.md)).

## Features

- **Eight categories:** CHIME, BLOCK, BELL, SHAKE, SCRAPE, JINGLE, SKIN and JUNK. One is in memory at a time.
- **185 articulations** across the 24 keys: strikes, muted and damped strokes, velocity layers, round-robin takes,
  tuned variations, recorded rolls and sweeps, reversed sounds, and 31 tempo-synced gestures (doubles, flams,
  cascades, bursts, conga figures).
- **PITCH** in exact semitones, -12 to +12.
- **STRETCH** (50 to 200 %) plays rolls and gestures slower or faster, as a tape does: the pitch moves with the speed.
- **AGE:** a sampler of the records' era, from the clean recording to gritty, tuned for each category.
- **DAMP, ATTACK, DYNAMICS, SPACE** (a small stereo room), **REVERSE**, and **LOCKED** or **HUMAN** playback.
- **Every key plays out whole:** a tap or the shortest sequencer step plays the complete strike, roll or gesture.
- **13 factory sounds** on TRINKET's own page, and an eight-page Help guide with CPU and memory diagnostics.

## Requirements

| | |
| --- | --- |
| Unit | OP-1 Field, OS 1.7.3 |
| open-field | **base 65 or later** (a drum engine that sounds needs 63, its saved values 65); tested with base 67 |
| Pack | `trinket.pack`, 78,096 bytes, version 5, level 10 drum engine, changes no firmware place |
| Memory | one working-memory ask of 2,097,152 bytes (one category), plus 9,188 bytes for each of the drum's 8 voices |
| Disk | the sample library: 415 `.fnr` files, 13,293,782 bytes (12.7 MiB), in the pack's `trinket` folder |
| CPU | declares 40,000 cycles a voice block |

An older base leaves the pack out: its card carries both marks.

## Install

Short version ([INSTALLATION.md](INSTALLATION.md) has every step):

1. Install open-field, base 65 or later.
2. Put `trinket.pack` on the unit from the install page, or copy it into `packs`. Restart: the base makes the
   `trinket` folder.
3. In disk mode, copy the 415 `.fnr` files from the ZIP's `trinket` folder into the unit's `trinket` folder. Restart.
4. On a drum sound that plays the drum sampler (any kit), press `shift` + `T1` and choose `trinket`.

The install page installs the pack only. The sample library always comes from the ZIP: without it the page reads
`FILES MISSING: SEE README` and plays nothing.

## Controls

| Knob | Turn | With shift | Click |
| --- | --- | --- | --- |
| Dark blue | SOURCE: the category | STRETCH: 50 to 200 % | next category (shift: back) |
| Tan | PITCH: -12 to +12 semitones | ATTACK | LOCKED / HUMAN |
| White | DAMP | DYNAMICS | REVERSE on / off |
| Orange | AGE | SPACE | factory sounds |

T1 to T4 and every other key work as ever. Hold Help for the guide, and turn the dark blue knob to change its page.
Every key, every value and the factory sounds are in the [manual](docs/MANUAL.md).

| STRETCH | Speed | Pitch |
| --- | --- | --- |
| 50 % | twice as fast | an octave up |
| 100 % | as recorded | as recorded |
| 200 % | half as fast | an octave down |

STRETCH changes pitch on purpose. It applies to rolls, sweeps, scrapes and gestures; single strikes are not changed.

| STRETCH on a roll | Help: playing |
| --- | --- |
| ![STRETCH](docs/pictures/shift_stretch.png) | ![Help page 4](docs/pictures/help_playing.png) |

The page pictures are drawn on a computer by TRINKET's own page code, with open-field's painting functions.

## Limitations

- **Eight voices.** TRINKET plays on the drum's eight voices. Long one-shots (rolls, sweeps) hold a voice until they
  end; beyond eight sounding notes, the unit takes the oldest voice, which ends in 3 ms, as with the drum sampler.
- **One category in memory at a time.** Another loads in about 1 to 2 s; its notes are silent until it is in.
- More in [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## More documentation

[Installation](INSTALLATION.md) · [Manual](docs/MANUAL.md) · [Known limitations](KNOWN_LIMITATIONS.md) ·
[Testing](TESTING.md) · [Changelog](CHANGELOG.md) · [Building](BUILDING.md) · [Credits](CREDITS.md) ·
[Sources, file by file](docs/SOURCES.md)

## License and credits

- **Source code:** MIT ([LICENSE](LICENSE)).
- **Sample library** (`library/trinket/*.fnr`): CC0 1.0 ([LICENSE-SAMPLES.md](LICENSE-SAMPLES.md)), made from the
  Versilian Community Sample Library (VCSL) by Versilian Studios, itself CC0 1.0 ([CREDITS.md](CREDITS.md)).
- **Notice:** "OP-1 Field" identifies the compatible hardware only ([NOTICE.md](NOTICE.md)).
