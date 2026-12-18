# Testing

## On an OP-1 Field

Tested on one OP-1 Field, OS 1.7.3, base 67, by its owner, across five development packs. The released file is the
last of them (pack 5), unchanged.

| What | Result |
| --- | --- |
| Playing the categories (pack 1; some CHIME rolls cut out, fixed in pack 2) | found and fixed |
| CHIME playback, overlapping gestures, general performance | PASS (pack 2) |
| One-shot playback: a tap plays the whole roll or gesture | PASS (pack 3) |
| Sequencer and recording to tape | PASS (pack 3) |
| PITCH in exact semitones | PASS (pack 4) |
| STRETCH as varispeed sounds natural, on recorded and generated gestures | PASS (pack 5) |
| General stability (pack 4), and overlapping gestures, sequencer and tape at STRETCH 50 and 200 % | PASS (packs 4 and 5) |

**Not tested:** other units, very long sessions, a full disk, other bases than 67, and heavy combinations with other
packs.

## On a computer

These prove logic, never behaviour on the unit. In the source (`src/tests/`):
- **Engine** (`trinket_host_test.cpp`): 118,183 checks. Every key of every category is rendered and its output hashed
  against the approved sound; the library's zones; every key sounds and ends; a tap plays what a hold plays; LOCKED and
  HUMAN; STRETCH's spacing and playback rate (within 1 cent) for every gesture and roll; PITCH's semitones (within 0.1
  cent); DAMP, AGE, SPACE, REVERSE and note endings.
- **Loader** (`trinket_load_test.cpp`): 74 checks over the 415 files: whole categories only, missing files, disk mode.
- **Page** (`trinket_page_test.cpp`): 300 checks with open-field's own painting code: layout, keys and clicks.
- **Compiled code** (`trinket_compare.py`): the Blackfin build matches the computer build over 200 random sessions
  (660,969 voice blocks). A cycle model of the worst cases (eight voices, AGE and SPACE 100) gives about 45,000 at
  most, 52,000 on a note's first block, against the 40,000 declared.
- **Imports** (`trinket_imports.py`): the pack uses only functions the base offers.
