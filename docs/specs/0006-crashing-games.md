# 0006: Games that crash

## Problem

Eleven games crash within seconds of starting, and six more go outside their memory without always crashing. On a
console that can hang it.

| Games | When | Cause |
|---|---|---|
| `sonicwi`, `aerofgtb`, `aerofgtc` | Frame 48, both builds | `aerofgtbTileBackground_2` lets x reach 351 in rows of 320 (`d_aerofgt.cpp:4009`). Check the first background and the sprites too |
| `tigeroad`, `tigeroadb`, `toramich`, `f1dream`, `f1dreamb` | Frame 1, big-endian only | `d_tigeroad.cpp` has no byte swaps: a swapped tile number reads past the graphics (line 766) |
| `ashnojoe`, `scessjoe` | Frame 314, big-endian only | `d_ashnojoe.cpp` has no byte swaps either: see lines 436, 458 and 496 |
| `quiz18k` | Frame 279, both builds | Not known. A NULL pointer, in `d_welltris.cpp` |
| `agress`, `agressb` | Doesn't always crash | `update_pixels` writes two pixels for each x, but lets x reach 255 instead of 159 (`d_blockout.cpp:201`) |
| `mslug4`, `mslug4h`, `ms4plus`, `pnyaa` | As it starts | `PCM2DecryptV` copies 16 bytes whatever its step, so the last copy reads past the end (`d_neogeo.cpp:1363`) |

Also look at `welltrisj`, which failed only with guard pages, and `fcrash`, which once aborted as it ended.

## What to do

Fix each in its driver. For the byte order, use `BURN_ENDIAN_SWAP_INT16` where the 68000's memory is read or written as
16 bits, as the drivers already ported do. `f1dream` also passes its protection values through that memory (line 326).

One commit for each driver file.

## Done when

- [x] All of them run 3,600 frames in both builds, with guard pages, and end well.
- [x] `tigeroad`, `f1dream` and `ashnojoe` show the same images in both builds.
- [x] The other games of `d_aerofgt.cpp`, `d_blockout.cpp` and `d_neogeo.cpp` keep their hashes.
- [ ] `sonicwi` and `tigeroad` have been played on a console.

## Found

- `quiz18k` and `welltrisj` ran the Z80 for hundreds of millions of cycles when it was a few ahead of the 68000, past
  the end of the sound buffer (`d_welltris.cpp`, `cpu_sync`).
- `fcrash` ran and ended well.

Checked with the test bench. Not tried on a console.
