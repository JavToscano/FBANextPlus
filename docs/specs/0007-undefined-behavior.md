# 0007: Right only by luck

## Problem

Three bugs don't show on the console's build today, but a new compiler or other options could bring them out.

- **Colors:** 80 games, all but Demon's World of Toaplan's and Raizing's, and Act-Fancer and Trio The Punch. The ones
  looked at are right in the big-endian build, and some are wrong in the little-endian one: Batsugun on bright green,
  Battle Garegga on blue. Rally Bike is the exception: its cars differ too, which colors don't explain.
- **Memory:** IGS PGM games, such as Knights of Valour, DoDonPachi DOJ and Ketsui. In the bench they crash as they end,
  and Ketsui and ESPGaluda as they start, since those start twice. The console's `malloc` may well hide it.
- **Sound:** some of Seta's games, such as Guardians and Deer Hunting USA, don't sound the same twice in the bench,
  unless it clears the memory for them.

## Cause

- `CalcCol()` uses `r`, `g` and `b` to work out their own first values (`src/burn/drv/toaplan/toa_palette.cpp:24`). So
  does `palette_update()` (`src/burn/drv/dataeast/d_actfancr.cpp:211`).
- `pgm_run.cpp:514` calls `realloc()` on a block from `BurnMalloc()`. If it moves, the memory manager still has the old
  address, and frees it again at the end.
- `x1010_sound_init()` doesn't clear the chip it allocates (`src/burn/snd/x1010.cpp:192`).

## What to do

- Work out the five or four bits first, and then copy their top bits into the low ones.
- Allocate the smaller block with `BurnMalloc()`, copy, and free the first with `BurnFree()`. Or leave it at its first
  size, if the memory isn't needed.
- Clear the chip.

The bench only brings out the colors if the little-endian build is made without optimizations: change `Release` to
`Debug` for it in `xsdk/tests/in_docker.sh`.

## Done when

- [x] The compiler has no `-Wuninitialized` warnings left in those two files.
- [x] Toaplan's and Act-Fancer's games show the same images in both builds. Any that still differ are listed here, with
      the reason. `rallybik` probably needs a look at its sprites' byte order.
- [x] The games of `d_pgm.cpp` start and end well in the bench, with guard pages.
- [ ] On a console, `batsugun` has its right colors, and `kov` and `ket` start and end.

## Found

- All 98 of Toaplan's and Act-Fancer's show the same images in both builds, with an unoptimized reference. The
  big-endian images changed too, in the colors' low bits.
- Demon's World showed nothing on big-endian: the opcodes patched in weren't swapped. Rally Bike's sprites weren't
  swapped either.
- With guard pages, 17 PGM games with an ARM7 also crashed as they started running: its page table wasn't cleared.
- GCC reports no `-Wuninitialized` warnings in the two files, neither now nor before.
- Of `d_pgm.cpp`, 52 games start and end well; 7 lack ROMs. 35 show different images in both builds, which isn't part
  of this spec.

Checked with the test bench. Not tried on a console.
