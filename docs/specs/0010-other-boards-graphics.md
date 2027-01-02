# 0010: Other boards' graphics

## Problem

These games look wrong in the big-endian build. One to five were looked at for each file, and the rest are assumed to be
the same.

| File, in `src/burn/drv` | Games | What is seen |
|---|---|---|
| `capcom/d_cps1.cpp`, bootlegs only | `daimakaib`, `punipic`, `punipic2`, `punipic3`, `sgyxz`, `wof3jsa`, `wof3sj`, `wof3sja`, `wofb`, `wofh`, `wofha`, `wofsj`, `wofsja` | Black |
| `psikyo/d_psikyo4.cpp` | `hgkairak`, `hotdebut`, `hotgm4ev`, `hotgmck`, `hotgmck3`, `hotgmcki`, `loderndf`, `loderndfa` | Stuck on test screens |
| `dataeast/d_simpl156.cpp` | `candance`, `chainrec`, `charlien`, `gangonta`, `joemacr`, `joemacra`, `magdrop`, `magdropp`, `osman`, `prtytime` | Backgrounds missing |
| `pre90s/d_madgear.cpp` | `lastduel`, `lastduelb`, `lastduelj`, `lastduelo`, `ledstorm`, `ledstorm2`, `madgear`, `madgearj` | Backgrounds missing |
| `pre90s/d_rpunch.cpp` | `rabiolep`, `rpunch`, `svolley`, `svolleyk`, `svolleyu` | Garbage |
| `pre90s/d_bionicc.cpp` | `bionicc`, `bionicc1`, `bionicc2`, `topsecrt` | Garbage |
| `pst90s/d_wwfwfest.cpp` | `wwfwfest`, `wwfwfesta`, `wwfwfestb`, `wwfwfestj` | Garbage |
| `toaplan/d_demonwld.cpp` | `demonwld`, `demonwld1`, `demonwld2`, `demonwld3` | Black |
| `pst90s/d_shadfrce.cpp` | `shadfrce`, `shadfrcej`, `shadfrcejv2` | Black or missing text |
| `pst90s/d_taotaido.cpp` | `taotaido`, `taotaidoa` | Garbage |
| `konami/d_twin16.cpp` | `fround`, `froundl` | Garbage in the background |
| `cave/d_korokoro.cpp` | `crusherm`, `korokoro` | Wrong colors |
| `pre90s/d_ginganin.cpp` | `ginganin`, `ginganina` | Backgrounds missing |
| `dataeast/d_backfire.cpp` | `backfire` | Garbage |
| `pst90s/d_dcon.cpp` | `sdgndmps` | Black |
| `pst90s/d_hyperpac.cpp` | `wintbob` | Black |
| `sega/d_outrun.cpp` | `outrunb` | Black |
| `taito/d_superchs.cpp` | `superchsj` | Characters missing |
| `pst90s/d_f1gp.cpp` | `f1gp2` | Parts missing |
| `pre90s/d_meijinsn.cpp` | `meijinsn` | Wrong colors |
| `pst90s/d_unico.cpp` | `zeropnt2` | Parts out of place |
| `pst90s/d_seta.cpp` | `crazyfgt`, `metafox` | Black |
| `pst90s/d_nmk16.cpp` | `hachamf` | Black |

## Cause

The 68000 is big-endian, and the core keeps its memory with each pair of bytes swapped, on every machine. Code that
reads that memory as 16 bits has to swap them back on the console, with `BURN_ENDIAN_SWAP_INT16`. Where it's missing,
tile numbers, positions and colors come out wrong.

That's certain for the files without a single swap, such as `d_bionicc.cpp`, `d_madgear.cpp`, `d_rpunch.cpp`,
`d_ginganin.cpp`, `d_shadfrce.cpp` and `d_demonwld.cpp`. For the rest it's the likely cause.

## What to do

Find every read and write of emulated memory as 16 or 32 bits, and add the swap. Leave alone values that never go
through the emulated CPU, such as the program's own tables and buffers. The little-endian build is the reference.

One pull request for each file, those with more games first.

## Looked at afterwards

These differed too, but their pictures didn't say which build was right. All of them were wrong on the console, and now
show the same images in both builds.

| Games | Where it was |
|---|---|
| CPS2's Phoenix editions | Sprites written to memory, `capcom/d_cps2.cpp` |
| `dinopic`, `dinopic2`, `dinotpic` | Bootleg registers, `capcom/d_cps1.cpp` |
| Strider's clones | Star field, `capcom/cps_draw.cpp` |
| Psikyo's 13 games | DIP switches and palette, `psikyo/` |
| `legion`, `cclimbr2`, `kozure`, `terrafb` | Scroll registers, `pre90s/d_armedf.cpp` |
| `ffantasy`, `hippodrm`, `secretag`, `slyspy` | Chip registers, `dataeast/d_dec0.cpp` |
| `funkyjet` | Protection memory, `dataeast/d_funkyjet.cpp` |
| `photoy2k` and other PGM games | ARM7 memory, `cpu/arm7_intf.cpp` |
| `darius2`, Warrior Blade | Sprites, `taito/d_darius2.cpp` |
| `blockout`, `agress` | Palette and bitmap, `pre90s/d_blockout.cpp` |
| `angelkds` | Controls half cleared, `sega/d_angelkds.cpp` |
| `lans2004`, `kf10thep` | Opcode tests, `neogeo/d_neogeo.cpp` |
| `gprider`, `aburner2` | Alternate tile maps, `sega/sys16_gfx.cpp` |
| `desertbr` | The System 18's second video chip, `sega/genesis_vid.cpp` |
| `dragnblz`, `mjgtaste` | Tile ROM test window, `psikyo/d_psikyosh.cpp` |
| `tetrbx`, `shinfz` | ROM decryption, `sega/d_sys16b.cpp` |

## Still different

Not part of this spec, and not looked at: 24 PGM games (among them `kovplus`, `killbld`, `olds`, `martmast`,
`dmnfrnt`, `ddpdoj`), nine CPS3 games, `dunkshot`, `galspnbl`, `hotpinbl`, `gotcha`, `ppchamp`, `mcatadv`, `guwange`,
`fullthrl`, `topspeed`, `kf2k3pcb` and `neocdz`.

## Done when

- [x] Each game in the table shows the same images in both builds, or is listed here with the reason.
- [x] Each of the undecided has been moved to the table, or crossed out with the reason.
- [ ] One game for each file has been played on a console.
