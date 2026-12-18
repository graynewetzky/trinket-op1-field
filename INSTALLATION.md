# Installing TRINKET

You need an OP-1 Field on OS 1.7.3 with [open-field](https://github.com/LaP0573/open-field) installed, at **base 65 or
later**. The install page brings the base up to date. Back up your tapes, sounds and packs first.

Download [trinket-v1.0.0.zip](https://github.com/graynewetzky/trinket-op1-field/releases/download/v1.0.0/trinket-v1.0.0.zip) and unzip it. It holds:
- `trinket.pack`;
- the `trinket` folder (415 `.fnr` sample files);
- the documentation;
- `SHA256SUMS.txt`.

## 1. The pack

Use either way:
- **Install page:** choose TRINKET in the packs section and press **+**. Confirm with T1 on the unit.
- **By hand:** in disk mode, copy `trinket.pack` into the unit's `packs` folder.

Then restart the unit normally. At that start the base makes TRINKET's `trinket` folder.

## 2. The sample library

The install page cannot copy the library, so this step is always by hand.

1. Start the unit in disk mode. On macOS, Finder does not mount the OP-1 Field: use an MTP client such as OpenMTP.
2. Copy all 415 `.fnr` files from the ZIP's `trinket` folder into the unit's `trinket` folder. Copy the files
   themselves, not the folder.
3. Disk mode lists only the first 64 files of a folder. The others are there all the same.
4. Leave disk mode and restart.

The library takes 13,293,782 bytes (12.7 MiB) of disk. To check your copy before copying it, run
`shasum -a 256 -c SHA256SUMS.txt` in the unzipped folder.

## 3. Play

Pick a drum sound that plays the drum sampler (any kit), press `shift` + `T1` and choose `trinket`. The kit is not
heard while the sound rides TRINKET; picking a kit again gives the sound back to the drum sampler. Click the orange
knob for the factory sounds, or start from the knobs. Save the drum sound to keep its settings.

| The page shows | Meaning |
| --- | --- |
| `LOADING SKIN 45%` | A category is loading (about 1 to 2 s). Its notes are silent until it is in. |
| `FILES MISSING: SEE README` | The sample files are not in the `trinket` folder, or not all of them. Repeat step 2. |
| `WAITING FOR MEMORY` or `NO MEMORY: SILENT` | Other packs hold the memory TRINKET asks for (2 MiB). Turn one off, or restart. |

## Updating and removing

- **Updating:** replace `trinket.pack`. The sample files are the same for every 1.x release unless its notes say
  otherwise.
- **Removing:** take the pack away on the install page. The `trinket` folder and its files stay on the unit until you
  delete them in disk mode.
