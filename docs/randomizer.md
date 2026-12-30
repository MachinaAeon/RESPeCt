# Randomizer and BioRand characters: work in progress

The state of private test 8 (v0.8.5-test8). Not merged, not released.

## What's here
- `port/src/encounters.c`, `encounter_spots.inc`: random encounters. The list a room's enemies are loaded from is rolled from a seed; walls, floor heights, hits through walls.
- `port/src/banks.c`: three and more enemy programs in a room, and a table of notes for each enemy by its place (the disc's have room for two Lickers or Ivies).
- `port/src/items.c`, `item_logic.inc`: shuffled items. A layout is kept only if the game can be finished from every situation it can lead to.
- `port/src/biocast.c`, `biomoves.inc`, `biomenu.inc`, `swapmodel.c`: characters from the player's own BioRand packs, in their own movements. None of the packs are, or may be, in this repository.
- `port/src/mods/modmem.c`, `port/decomp/gs_drivers.c`: the drawing lists have the last 2 MB of the extra memory; models end below them.

With all of it off, the game's memory is identical to v0.7.0's in the rooms compared.

## Still to do
- The third kind of enemy in a room and on is silent: its sound bank doesn't open (sound memory full).
- Yawn, with its own movements, in the alligator's place.
- Random rooms. Sounds to match the BioRand characters.
- Softer edges for see-through smoke (needs `render_gpu.dxbc` made again on Windows).
- Spanish, French and Portuguese for the new texts (`tools/check_lang.py`).
- Decide on the modern-model swap folder (`swapmodel.c`, experiment).
- Tell BioRand's author before announcing it.
