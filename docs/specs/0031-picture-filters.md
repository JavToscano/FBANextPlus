# 0031: A filter that keeps the drawings, and lighter scanlines

## Problem

The picture is either smoothed, which blurs it, or sharp, with square steps on slopes and curves. Scanlines are on or
off, and on they're strong.

A player asked for both, after the "AdvanceMAME" filter of an emulator on the first Xbox.

## What to do

- Add "AdvMAME" to "Image" on the pause screen, beside "Smooth" and "Sharp". It's
  [AdvanceMAME's Scale2x](https://www.scale2x.it): slopes and curves get smoother without blurring, and no color is
  made up.
- Write it from the algorithm's description, in the pixel shader (`xsdk/game.frag`). AdvanceMAME's own code is GPL,
  which `src/license.txt` doesn't fit.
- Replace "Scanlines" on and off with off, 25, 50, 75 and 100%, where 100% is today's.
- Settings saved by an older version keep their picture: "on" reads as 100%.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`.

## Done when

- [ ] Each choice changes the picture on a console, without losing speed, vertical games included.
- [ ] With "Sharp" and scanlines off, the image is the same as before.
- [ ] A `settings.txt` from 0.4 with scanlines on shows them at 100%.
