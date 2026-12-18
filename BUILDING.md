# Building and testing

Nothing here is needed to use TRINKET: install from the release ZIP ([INSTALLATION.md](INSTALLATION.md)). To rebuild
`trinket.pack` and check that it is byte-identical:

1. Clone open-field at the commit TRINKET was built with, and fetch its toolchain (open-field's `docs/build.md`):
   ```bash
   git clone https://github.com/LaP0573/open-field.git
   git -C open-field checkout 45233af4aa8f7db6c93562a569b36eb7f3932600
   git clone https://github.com/etcetc000/open-xy.git open-field/open-xy
   git -C open-field/open-xy checkout 9a6b1b8a7fb5d1b06f00ab2bf2955ffb48f3e765
   python3 open-field/open-xy/sdk.py toolchain fetch
   ```
2. From the root of this repository:
   ```bash
   OPEN_FIELD=/path/to/open-field sh scripts/build.sh
   ```
   ```bash
   OPEN_FIELD=/path/to/open-field sh tests/run.sh
   ```
Expected: `trinket.pack` 78,096 bytes, SHA-256 `7e7dfce2cb1766471f988904f18aff181e40c21efef30962c46f9faa27f3f461`. The page test ends with `300 checks, 0 failures`.

## Source layout

| Path | What |
| --- | --- |
| `src/trinket.cpp` | The pack: render, the frame (loading, page, factory sounds, diagnostics) and the keys |
| `src/trinket_core.h` | The engine: heads, gestures, PITCH and STRETCH, DAMP, AGE, SPACE |
| `src/trinket_load.h`, `src/funeral_play.h`, `src/funeral_factory.h` | The loader of the `.fnr` chunks into the one-category slot |
| `src/trinket_ui.h` | The page and the Help guide |
| `src/trinket_map.h`, `src/trinket_tables.h` | Generated: the library's map, and the curves and tables |
| `src/recipe.json`, `src/trinket_card.s` | The pack's recipe, and its card (from open-field's `tools/pack_build.py card`) |
| `src/tools/` | The library build (`trinket_library.py`, `trinket_prep.cpp`), the tables (`trinket_tables.py`, `makeup.json`) |
| `src/tests/` | The host tests and the compiled-code harness |
| `src/lab/` | The engine on a computer (`trinket_render.cpp`) and the audition scripts |
| `library/trinket/` | The sample library, as released (415 `.fnr` files) |
| `dist/` | The released `trinket.pack` and its checksum |
| `scripts/` | `build.sh`, `package.py` (the release ZIP), `make_icon.py` (the catalog picture) |

## The sample library and the engine test

The recordings stay outside this repository. Get VCSL at the commit in [CREDITS.md](CREDITS.md), then:

```bash
c++ -std=c++11 -O2 src/tools/trinket_prep.cpp -o trinket_prep
```

```bash
python3 -I src/tools/trinket_library.py --source <vcsl> --prep ./trinket_prep --out <out>
```

It writes the banks (`<out>/<category>_bN.raw`), the pack's files (`<out>/trinket/`), `src/trinket_map.h` and the
sources list. The library in `library/trinket/` is the output of this build; it was not re-run for the release. With
`<out>`, the engine and loader tests run too:

```bash
OPEN_FIELD=/path/to/open-field TRINKET_BANKS=<out> sh tests/run.sh
```

The compiled-code harness (`src/tests/trinket_compare.py`) compares against git tags of the development branch, so it
runs only inside an open-field checkout with TRINKET at `examples/trinket`.

## Engine notes

- **Voices.** The unit keeps the voices, the pan and the mix. TRINKET renders one voice block of 128 frames at a time
  at 88.2 kHz (open-field's level 10 drum engine that sounds).
- **Threads.** The audio thread reads only categories already whole in memory. Loading runs in the frame callback.
- **Memory.** One working-memory ask of 2,097,152 bytes, and 9,188 bytes a voice. Nothing is written outside them.
- **Firmware.** TRINKET changes no place of the firmware. It uses only the base's functions: memory, files, pages and
  painting, more values and the log.
