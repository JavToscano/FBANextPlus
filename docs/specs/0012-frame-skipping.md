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

- [ ] `gunforce` and `dragnblz` keep their speed and sound on a console.
- [ ] Games that already keep up never skip a frame.
- [ ] Street Fighter III has fewer sound gaps than before: 10 in the session measured.
