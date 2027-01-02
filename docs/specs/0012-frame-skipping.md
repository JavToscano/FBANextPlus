# 0012: Frame skipping

## Problem

When the core takes over 16.7 ms for a frame, the game slows down and its sound breaks up. About 20 games are expected
to be near that or past it. These are estimates, from times in the bench and six games measured on both:

| Games | Time for a frame |
|---|---|
| `sbombera` | About 40 ms |
| `cndi`, `ducki`, `dwi`, `ghostbi`, `ironclad`, `robocopi`, `tmnti` | 25 to 28 ms |
| `gunforce`, `lethalth`, `dragnblz`, `photoy2k`, `joemacr`, `opwolf3` | 16 to 19 ms |

Street Fighter III takes 10 to 11 ms, measured on the console, but has peaks of up to 51.

## What to do

- **Measure first:** play one game of each row on a console and write its real times here.
- When the sound waiting to play runs low, run the next frame without drawing it, with `pBurnDraw` set to NULL. Its
  sound and inputs carry on.
- Skip at most three frames in a row, so the image keeps moving.
- Log how many were skipped.

Some drivers may work out part of the game as they draw. Compare the sound and later images of a run with skipped frames
with those of one without, in the bench (0001) if it's ready.

If a game can't keep up even without drawing, skipping doesn't help it. Say so here, and leave it.

## Done when

- [x] `dragnblz` keeps its speed and sound on a console, after its first ten seconds. `gunforce` can't, as skipping
      doesn't help it: [0020](0020-gunforce-speed.md).
- [x] Games that already keep up never skip a frame.
- [x] Street Fighter III has fewer sound gaps than before: 10 in the session measured.

## Measured on a console

| Game | Core, frame drawn | Core, frame not drawn |
|---|---|---|
| Gunforce (`gunforceu`) | 18 to 19 ms | 17.6 to 18 ms |
| Space Bomber (`sbomber`), at its start | up to 46 ms | 42 ms |
| Iron Clad (`ironclad`) | 3.6 to 4.5 ms | none skipped |
| Street Fighter III 3rd Strike | 5 to 11 ms, up to 33 | 3 to 12 ms |

Gunforce can't keep up even without drawing: nearly all its time is the emulated hardware's, so skipping doesn't help
it. It runs at about 54 images a second, with gaps in its sound. Once a frame that wasn't drawn takes a whole refresh,
none is skipped for ten seconds.

Street Fighter III had 1 sound gap, where it had 10. Street Fighter II, Marvel vs. Capcom and Iron Clad never skipped a
frame. Dragon Blaze (`dragnblz`) ran at 51 images a second for its first ten seconds, with frames of up to 48 ms,
and at 60 without gaps after them.

In the bench, with three frames in four not drawn, no game stops. The slow games of the table above show the same images
and sound the same; 279 others change some image, and 23 of them their sound.
