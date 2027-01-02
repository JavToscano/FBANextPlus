# 0030: More arcade games

## Problem

The emulator is FB Alpha 0.2.97.31. Its successor, FB Neo, runs many arcade games that it doesn't, such as Mortal
Kombat, NBA Jam, Rampage, BurgerTime, Q*bert, Raiden II and Raiden Fighters.

The list in the program only shows games whose ROM is in the `roms` folder, so a game missing from it isn't always
missing from the emulator. Donkey Kong, for one, is already supported.

Compared with FB Neo at `579b12768`, 424 of its arcade driver files have no file of the same name here. A driver file
holds one or more games, and some may only be renamed or split, so check each one before porting it.

## What to do

Bring drivers over from FB Neo, pinned at one commit, instead of replacing the whole emulator, which would undo the
fixes made here. One pull request per board, with what it needs (CPU and sound cores).

| Order | Board | Games such as | To know before starting |
|---|---|---|---|
| 1 | Older 8 and 16 bit boards | BurgerTime, Q*bert, Punch-Out!!, Popeye | Light; most CPUs are here already |
| 2 | Midway MCR | Rampage, Tapper | Light |
| 3 | Seibu | Raiden II | The protection comes with the driver |
| 4 | Atari | Asteroids, Paperboy | Vector games need drawing that isn't here |
| 5 | Midway T, W and X units | Mortal Kombat, NBA Jam | Needs the TMS34010 CPU; measure speed first |
| 6 | Seibu SPI | Raiden Fighters | Needs a 386 CPU; may be too slow |

Only games the console runs at full speed come over. Before porting boards 5 and 6, port one game and measure it on a
console; if it's too slow, leave the board out.

Games from the late 1990s and 2000s have their own order, in [0045](0045-modern-games.md).

Out of scope, as too heavy for the console: Sega Model 1 and 2, Namco System 10 to 22, Sony ZN, Cave CV1000 and Killer
Instinct.

Also: `zaxxon` and four other games are in the code here but left out of `driverlist.h`. Find out why before adding
them.

FB Neo's license, like FB Alpha's, forbids selling and asks for changes to be published. Keep its notices with the code
brought over.

## Done when

- [ ] Every game added plays at full speed on a console. A board that can't is noted here as left out.
- [ ] The test bench runs the new games in both byte orders without crashes.
- [ ] Games that worked before give the same images and sound on the bench.

## Driver files to check

This is everything FB Neo has and this code doesn't, including what's out of scope.

- `atari` (29): akkaarrh, arcadecl, atarig1, atarig42, atarigt, atarigx2, atarisy1, atarisy2, badlands, batman,
  blstroid, dragrace, eprom, klax, liberatr, marblmd2, missile, offtwall, rampart, relief, shuuz, skullxbo, skyraid,
  thunderj, toobin, tunhunt, videopin, vindictr, xybots
- `capcom` (1): cps2_custom
- `cave` (1): cv1k
- `dataeast` (20): brkthru, bwing, chanbara, compgolf, dblewing, deco156, deco32, decocass, decomlc, dreambal, kchamp,
  liberate, madmotor, metlclsh, mirage, pcktgal, progolf, shootout, sshangha, stadhero
- `galaxian` (1): 119
- `irem` (6): bkungfu, m107, m52, m57, m58, travrusa
- `konami` (40): asterix, battlnts, bishi, bladestl, chqflag, circusc, combatsc, dbz, ddribble, divebomb, fastlane,
  finalzr, flkatck, gijoe, hyperspt, ironhors, jackal, jailbrek, junofrst, konamigx, labyrunr, lethal, megazone,
  mikie, moo, mystwarr, nemesis, pandoras, pingpong, rockrage, rocnrope, sbasketb, shaolins, timeplt, tp84, trackfld,
  tutankhm, wecleman, xexex, yiear
- `midway` (5): kinst, tunit, wunit, xunit, yunit
- `pgm2` (1): pgm2
- `pre90s` (197): aeroboto, akazukin, alinvade, alpha68k, alpha68k1, alpha68k2, amspdwy, apache3, argus, asteroids,
  astrocde, bagman, battlane, battlex, bbusters, beaminv, berzerk, blockade, bogeyman, btime, bwidow, bzone, cabal,
  calorie, canyon, capbowl, carjmbre, cbasebal, ccastles, cchasm, cclimber, champbas, cheekyms, chinagat, cinemat,
  circus, citycon, cloak, cloud9, clshroad, cop01, copsnrob, cosmic, cvs, dacholer, darkmist, dday, ddayjlc, deadang,
  djboy, docastle, dogfgt, dorachan, dribling, drmicro, efdt, equites, espial, esripsys, ettrivia, exerion, exidy,
  exidy440, exprraid, exterm, fantland, fastfred, fcombat, firetrap, flipjack, flower, foodf, freekick, galgame,
  galivan, gaplus, goindol, gotya, gridlee, headonb, himesiki, holeland, hvyunit, invaders, iqblock, jedi, jrpacman,
  kingofbox, kncljoe, laserbat, lasso, lastduel, lazercmd, leland, lockon, magmax, mainsnk, mappy, mario, mastboyo,
  matmania, mcr, mcr3, mcr68, megasys1, metlfrzr, mhavoc, miconkit, millipede, mirax, mjkjidai, mmagic, mouser,
  mrjong, munchmo, mustache, namcos1, namcos86, naughtyb, ninjakd2, nitedrvr, olibochu, omegrace, pbaction, pengadvb,
  phoenix, pitnrun, polepos, popeye, popper, psychic5, pturn, punchout, qbert, quantum, r2dtank, redclash, safarir,
  sauro, seicross, senjyo, shangkid, shisen, shougi, sidearms, skyarmy, snk, snk6502, spacefb, spbactn, spdodgeb,
  speedbal, splndrbt, sprcros2, ssozumo, sstrangr, starwars, stfight, stuntair, sub, suna8, tagteam, tail2nose,
  tankbatt, tankbust, tattack, taxidriv, tbowl, tceptor, tehkanwc, tempest, thedeep, thepit, thief, tiamc1, timelimt,
  toypop, tsamurai, tubep, tx1, usgames, vampire, vastar, vball, vicdual, warpsped, warpwarp, williams, wink, wiping,
  wiz, xain, xxmissio, xyonix, zaccaria, zodiack, zwackery
- `pst90s` (80): 20pacgal, 3x3puzzl, artmagic, bestleag, bigstrkb, blackt96, bloodbro_ms, btoads, cischeat, cultures,
  cyclwarr, discoboy, dooyong, dreamwld, eolith, eolith16, expro02, f-32, fearless, fuukifg2, gaelco2, galpani3,
  glass, go2000, goori, gstream, hyprduel, igs011, inufuku, itech32, itech8, kickgoal, ladyfrog, legionna, limenko,
  littlerb, macrossp, megaphx, metro, missb2, mosaic, ms32, musclem, mwarr, namcona1, namconb1, namcos10, namcos11,
  namcos12, namcos2, namcos22, oneshot, onetwo, pasha2, patapata, pipedrm, pkscram, powerbal, ppmast93, rabbit,
  raiden2, sandscrp, sderby, seibuspi, shangha3, splash, ssv, supduck, targeth, tecmo16, tetrisp2, thoop2, topdrive,
  vamphalf, vegaeo, wrally, x2222, xorworld_ms, yunsung8, zn
- `sega` (11): appoooh, model1, model2, segac2, segae, segag80r, segag80v, segas32, sys24, turbo, y2
- `taito` (27): buggychl, crbaloon, cyclemb, exzisus, galastrm, gladiatr, groundfx, gunbuster, halleys, jollyjgr,
  ksayakyu, lsasquad, mexico86, msisaac, nycaptor, qix, rollrace, sbowling, ssrj, superqix, supridr, taitof3, taitoh,
  taitol, taitosj, undrfire, wyvernf0
- `toaplan` (5): enmadaio, slapfght, toaplan1, twincobr, wardner
