# 0008: Taito F2 and B graphics

## Problem

59 games draw characters in the wrong place, or not at all. In Puzzle Bobble most of the bubbles are missing.

- **Taito F2, 34** (`d_taitof2.cpp`): `cameltrya`, `deadconx`, `deadconxj`, `dinorex`, `dinorexj`, `dinorexu`,
  `dondokod`, `dondokodu`, `driveout`, `euroch92`, `footchmp`, `gunfront`, `gunfrontj`, `hthero`, `liquidk`, `liquidku`,
  `megablst`, `megablstj`, `megablstu`, `metalb`, `metalbj`, `mizubaku`, `mjnquest`, `mjnquestb`, `ninjak`, `pulirula`,
  `pulirulaj`, `qcrayon`, `qcrayon2`, `qjinsei`, `qzchikyu`, `qzquest`, `solfigtr`, `yuyugogo`.
- **Taito B, 25** (`d_taitob.cpp`): `ashura`, `ashuraj`, `ashurau`, `crimec`, `crimecu`, `hitice`, `hiticej`, `masterw`,
  `masterwj`, `masterwu`, `nastar`, `nastarw`, `pbobble`, `qzshowby`, `rambo3p`, `ryujin`, `sbm`, `selfeena`, `silentd`,
  `silentdj`, `silentdu`, `spacedx`, `spacedxj`, `spacedxo`, `viofight`.

## Cause

The 68000 is big-endian, and the core keeps its memory with each pair of bytes swapped, on every machine. Code that
reads that memory as 16 bits has to swap them back on the console, with `BURN_ENDIAN_SWAP_INT16`. Where it's missing,
tile numbers, positions and colors come out wrong.

Backgrounds are mostly right, so start with the sprites. In F2 look at `UpdateTaitoF2SpriteBanks`,
`TaitoF2UpdateSpritesActiveArea` and their buffers.

`src/burn/drv/taito/taitob_BE.patch`, as of commit `5e304ad`, looks like an attempt at Taito B. Read it, but don't apply
it as it is: it replaces the whole file, from an older revision.

## What to do

Find every read and write of emulated memory as 16 or 32 bits, and add the swap. Leave alone values that never go
through the emulated CPU, such as the program's own tables and buffers. The little-endian build is the reference.

One pull request for each of the two files.

## Done when

- [x] All 59 show the same images in both builds. Any that don't are listed here, with the reason.
- [x] The other games of both files keep their big-endian hashes.
- [ ] `pbobble`, `metalb` and `rambo3p` have been played on a console.

All 59 match. So do Operation Wolf 3's two versions, which draw with F2's sprite code. Checked with the test bench.
Not tried on a console.
