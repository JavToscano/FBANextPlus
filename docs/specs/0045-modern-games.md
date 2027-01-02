# 0045: More modern games

## Problem

[0030](0030-more-arcade-games.md) brings over FB Neo's games by board, starting with the oldest. Players also want
games from the late 1990s and 2000s. Some are already in the code here but don't work, such as The Gladiator and
S.V.G.; others, such as Puzz Loop, Vasara or Darius Gaiden, aren't here at all.

Year matters less than the CPU a game needs. Street Fighter III takes 10 to 11 ms of the 16.7 ms a frame has, measured
on a console, and its SH-2 runs at 25 MHz. Boards with CPUs at 100 MHz are a different problem from those at 20.

## What to do

Work in stages, from FB Neo at `579b12768`, the commit 0030 uses. Each row is one pull request or more, and each
stage can ship without the next. Do 0036 first: the frame counter it fixes is used by drivers.

### Stage 1: boards that are already here

| Order | Board | Games such as | What it takes |
|---|---|---|---|
| 1 | IGS PGM | The Gladiator, S.V.G., The Killing Blade Plus, Happy 6-in-1, Photo Y2K 2 | FB Neo's protection code and ROM lists; 16 sets from 2001 on are marked as not working here |
| 2 | Kaneko Super Nova | Puzz Loop, Sengeki Striker, Guts'n, Gals Panic 4 and S | Only Cyvern is here. The SH-2, sound and sprites are in the code; 14 games, plus versions |
| 3 | Neo Geo, CPS-1, CPS-2 and CPS-3 | Bang Bang Busters, Treasure of the Caribbean | Mostly other versions and hacks: choose them one by one, don't bring them all |

### Stage 2: new boards on CPUs that are already here

| Order | Board | Games such as | Missing here |
|---|---|---|---|
| 4 | Taito F3 | Darius Gaiden, Bubble Memories, Puzzle Bobble 2 and 3, Elevator Action Returns | The driver and its video |
| 5 | Dream World | Baryon, Gaia, Dream World | An 8051 (MCS-51) CPU |
| 6 | Macross Plus | Macross Plus | The driver |
| 7 | Data East MLC | Skull Fang, Avengers in Galactic Storm | The `deco146` chip |
| 8 | Konami Mystic Warriors | Mystic Warriors and its board's other games | More Konami video chips |

### Stage 3: boards that need a new CPU

Port the CPU and one game, measure it on a console, and only then port the rest.

| Order | Board | Games such as | New CPU |
|---|---|---|---|
| 9 | SSV | Vasara 1 and 2, Storm Blade, Change Air Blade | V60 at 16 MHz, and a uPD7725 |
| 10 | Jaleco Mega System 32 | The Game Paradise, P-47 Aces, Tetris Plus | V60, already done for 9; YMF271 sound |
| 11 | Eolith, Vamf x1/2, Limenko | Hidden Catch, Vamf x1/2, Wivern Wings, Super Bubble 2003 | Hyperstone E1-32, up to 50 MHz or more |
| 12 | Konami GX | Salamander 2, Sexy Parodius, Twin Bee Yahhoo! | TMS57002 sound processor; heavy video |

Midway and Seibu SPI stay in 0030, under the same rule.

### Stage 4: one experiment

IGS PGM2 has Oriental Legend 2, Knights of Valour 2 New Legend and 3, KOF '98 Ultimate Match Hero and DoDonPachi
Dai-Ou-Jou Tamashii. Its ARM9 runs at 100 MHz, four times the clock of Street Fighter III's SH-2, so an interpreter
probably won't reach full speed. Port the CPU and one game without sound, and time it on a console. If it misses the
limit below, write the time here and stop.

Cave CV1000 (Mushihime-Sama, Espgaluda II, Deathsmiles) stays out of scope, as in 0030. Its SH-3 runs at 102.4 MHz and
it also draws with a blitter in software. Look at it again only if PGM2 keeps its speed. FB Neo's recompiler doesn't
change this: it's for MIPS and writes x64 code, so the console would need a new one.

Also out: Namco System 10 to 22, Sega Model 1 and 2, Killer Instinct and SI Electronics Y2.

## Speed limit

Time the core on a console in the busiest scene found, not the title screen:

- **Up to 14 ms a frame:** the game comes over.
- **14 to 16.7 ms:** it comes over if frame skipping (0012) keeps its sound without gaps.
- **More:** it's left out, unless a fix brings it down. Note the time here either way.

## Take care with

- **Byte order.** FB Neo is written for little-endian computers. Check every read of 16 or 32 bits from ROM and RAM,
  and run the bench in both byte orders before trying a console.
- **Memory.** Modern games have larger ROMs. Note each board's largest game and the memory it takes once loaded.
- **Differences in the core.** FB Neo's drivers use newer helpers (`dtimer`, `rectangle`, `lowpass2`). Bring only the
  ones a board needs, and don't replace shared files that games here already use.
- **Save states.** Test them with the bench for every game added, as in 0022.
- **ROM sets.** PGM sets change with the new ROM lists, so a set that loads today may need files it didn't before.
  Say which in the release notes.
- **License.** No binary may support games with a copyright date less than three years old. That leaves out FB Neo's
  2025 and 2026 Neo Geo demos. Keep FB Neo's and MAME's notices with the code.

## Not known yet

No game here was run or timed for this plan. What's missing for each board was taken from what its FB Neo driver
includes, and "not working" from the marks in the code. Stage 1 may bring more, or less, than it seems.

## Done when

- [ ] Stage 1: the 16 PGM sets work, or the reason each doesn't is noted here, and Super Nova's games are in.
- [ ] Stage 2: each board is in, or noted here as left out with its time.
- [ ] Stage 3: each CPU has one game timed on a console before the rest of its board is ported.
- [ ] Stage 4: PGM2's time on a console is written here, with the decision.
- [ ] The bench runs every game added in both byte orders without crashes, and its save states work.
- [ ] Games that worked before give the same images and sound on the bench.
