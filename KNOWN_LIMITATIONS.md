# Known limitations

- **Eight voices.** TRINKET plays on the drum's eight voices, which the unit manages. A roll or sweep holds its voice
  until it ends (every key plays out whole). With more than eight notes sounding, the unit takes the oldest voice,
  which ends in 3 ms, as it does with the drum sampler. Tambourine rolls on every eighth note can keep seven voices busy.
- **Six strikes per voice.** Inside one note, up to six strikes of a gesture ring at once; a seventh retires the oldest
  over 40 ms.
- **The kit's play mode.** If the kit under the sound has keys in **group** play mode, a new note in that group cuts
  the last one in 3 ms. TRINKET's page hides the kit's settings, so ride TRINKET over a kit whose keys are not in group
  mode. The kit's other key settings (pitch, pan and so on) are not used.
- **One category in memory at a time.** Changing category loads up to 2 MB from disk (about 1 to 2 s); notes
  from the new category are silent until it is whole. Two drum sounds on different categories share the one slot: the
  sound on screen wins, otherwise the last one played.
- **STRETCH changes pitch.** It is varispeed by design. At 50 % with PITCH +12 the top octave can alias slightly, as
  with any sampler pitched up two octaves. A STRETCH change applies to the next note.
- **The library is copied by hand.** The install page installs the pack only.
- **Factory sounds live on TRINKET's page** (orange click), not in the unit's sound folders: the base bundles sound
  files for synth engines only.
- **Help page 6** says that ten values go with a saved sound. There are eleven: one is a retired value kept so that
  older sounds load, and does nothing.
- **CPU** was estimated with a cycle model; its worst block is about 45,000 cycles (52,000 on a note's first block)
  against the 40,000 declared, with AGE and SPACE at 100 on eight voices. On the unit no overload was heard, but no
  cycle figures from the unit were recorded. Help page 8 shows them.
