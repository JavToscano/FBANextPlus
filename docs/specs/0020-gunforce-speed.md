# 0020: Gunforce below full speed

## Problem

Gunforce runs at about 54 images a second on a console, not 60, and its sound has gaps. A frame takes 18 to 19 ms, and
there are 16.7.

Skipping frames (0012) doesn't help: a frame that isn't drawn still takes 17.6 to 18 ms. The time is the emulated
hardware's.

The game runs on Irem's M92 board (`src/burn/drv/irem/d_m92.cpp`), so its other games may be slow too. Only `gunforceu`
was measured.

## What to do

- Measure in the bench (0001) where a frame's time goes: the two CPUs, the sound chips or the rest.
- Make the slowest part faster, without changing the games' images or sound.
- If it can't be done, write here why, and leave it.

## Found and done

- Each frame drew the backgrounds even when it wasn't going to be shown, so skipping frames saved little. Now it
  doesn't.
- Drawing the backgrounds was the largest part: 46% of a frame on the computer the bench ran on, then the main CPU
  with 29%. It now passes over tiles with nothing to draw and does less for each pixel.
- In the bench's big-endian build, a drawn frame takes 11% less time and a skipped one 25% less, with the same images
  and sound in 3,000 frames of the board's games.
- Not measured on a console. It needed about 10% to reach 60 images a second.

## Done when

- [ ] `gunforce` runs at 60 images a second on a console, without gaps in its sound.
- [x] The games of `d_m92.cpp` keep their hashes in the bench.
