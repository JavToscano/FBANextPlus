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

## Done when

- [ ] `gunforce` runs at 60 images a second on a console, without gaps in its sound.
- [ ] The games of `d_m92.cpp` keep their hashes in the bench.
