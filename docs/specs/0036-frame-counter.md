# 0036: The frame counter never moves

## Problem

- Sprites that should flash stay solid, mostly in Data East's games.
- Top Speed's first 68000 never gets one of its interrupts.
- The clocks inside Ganbare! Marine Kun and Slap Shot run 60 times too fast.
- Street Fighter III 2nd Impact shows its widescreen mode cut at 384 pixels of 496.

None of it was seen on a console yet: it comes from reading the code.

## Cause

- The core leaves counting to its frontend. FBANext's did `nCurrentFrame++` (`src/burner/xbox/run.cpp` at `5e304ad`),
  and `run()` in `xsdk/main.cpp` doesn't. 40 driver files read it, as `nCurrentFrame` or `GetCurrentFrame()`.
- `BurnDrvInit()` sets it to 0 only in debug builds (`src/burn/burn.cpp:627`), so a loaded state's count would pass on
  to the next game.
- `Reinitialise()` is empty (`xsdk/frontend.cpp:20`), so the image keeps the size the game started with.

**Both parts go together.** With the counter alone, 2nd Impact's width reaches `cps3_gfx_width`, and `DrvDraw()` writes
496 pixels a row into an image made for 384 (`src/burn/drv/cps3/cps3run.cpp:1958`).

## What to do

- Set the counter to 0 as a game starts, and add 1 after each `BurnDrvFrame()`, those not drawn included. Do the same in
  `xsdk/tests/bench.cpp`, or it won't see what players do.
- When the driver changes its size, make an image of the new size and open the display again with its new shape, between
  frames. The pause screen and `nBurnPitch` have to follow it.
- Put the driver's size back as the game ends: `BurnDrvSetVisibleSize()` changes it for the rest of the session.
- Look at `d_backfire.cpp` too. It changes its size with a DIP switch, which the game options can now do while it runs.

## Done when

- [ ] The test bench, compared with a run from before, changes only games that read the counter.
- [ ] With guard pages, `sfiii2` and `backfire` don't write outside their image.
- [ ] `xsdk/tests/run.sh -l` loses no game that is offered states.
- [ ] On a console, `sfiii2` goes to widescreen and back, pauses in both, and starts well again.
- [ ] On a console, a Data East game's sprites flash, and `topspeed` plays.
