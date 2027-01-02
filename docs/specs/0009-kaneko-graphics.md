# 0009: Kaneko 16 graphics

## Problem

The 17 games of `d_kaneko16.cpp` that were tried show a black screen, or close to it: `bakubrkr`, `berlwall`,
`berlwallt`, `blazeon`, `bloodwar`, `bonkadv`, `explbrkr`, `gtmr`, `gtmr2`, `gtmr2a`, `gtmr2u`, `gtmra`, `gtmre`,
`gtmrusa`, `mgcrystl`, `mgcrystlj`, `mgcrystlo`.

## Cause

The 68000 is big-endian, and the core keeps its memory with each pair of bytes swapped, on every machine. Code that
reads that memory as 16 bits has to swap them back on the console, with `BURN_ENDIAN_SWAP_INT16`. Where it's missing,
tile numbers, positions and colors come out wrong.

This file has 26 accesses as 16 bits and not one swap. Besides the graphics, they include the protection chip's memory
(`Kaneko16MCURam` and `Kaneko16NVRam`, lines 1538 to 1741), which may be what keeps some games from starting.

## What to do

Find every read and write of emulated memory as 16 or 32 bits, and add the swap. Leave alone values that never go
through the emulated CPU, such as the program's own tables and buffers. The little-endian build is the reference.

Do the protection chip first, then the backgrounds, then the sprites.

`Kaneko16Bg15Data` holds pictures read from ROMs, not the CPU's memory. Check its order on its own.

## Done when

- [x] The 17 show the same images in both builds. Any that don't are listed here, with the reason.
- [x] `gtmr`, `bloodwar` and `bonkadv` have been played on a console.

Checked with the test bench, and with pictures of some of them. Played on a console.

On the console, Blood Warrior's fights were slow: its line-scrolled floor. Only what is on the screen is drawn now.
