# 0001: Test bench

## Problem

A change to the core can break any of 5,800 games, and trying them on a console takes hours. The review used a bench
that runs them all in about 20 minutes on a Mac with 10 cores, but it isn't in the repository.

## What to do

Add it in `xsdk/tests`, with a script that builds and runs it in Docker.

- **Two builds of the core:** big-endian PowerPC, as on the console (`_XBOX`, `WORDS_BIGENDIAN`) and run with
  `qemu-ppc`, and little-endian (`LSB_FIRST`) as the reference.
- **Each game in a process of its own,** with a time limit, the same presses every run, and a fixed clock.
- **For each game:** whether it started, ran and ended; a hash of the image every 20 frames; a hash of the sound; its
  time; how many colors it shows.
- **Guard pages** around the image and the sound and, in a slower mode, around each `BurnMalloc` block, naming the
  function that went outside.
- **A comparison** of the two builds, grouped by driver file, and another with a saved run.
- **Pictures** of chosen games from both builds, side by side.

ROMs are read from a folder given to the script. None, nor pictures of games, go in the repository.

## Done when

- [x] One command, given a folder of ROMs, writes the results and the comparison.
- [x] It takes names of games or of a driver file, to check a fix in about a minute.
- [x] On `38c8712` it finds the 11 crashes of 0006, and 255 games whose image differs. The review found 79 more, all of
      Toaplan's and Act-Fancer's (0007): its little-endian build was made without optimizations, which brings them out.
- [x] Two runs in a row give the same hashes, but for the sound of Sky Kid's four versions and Dragon Buster, which
      changes each time. Why isn't known.
- [x] `CONTRIBUTING.md` says how to use it.

## Limits

- It runs 10 seconds of each game, not a whole match.
- A difference doesn't say which build is wrong: look at the pictures. Batsugun, for one, was right on big-endian and
  wrong on little-endian (0007).
- Its times aren't the console's. For the six games measured on both, the console took about twice as long.
