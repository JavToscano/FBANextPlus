# 0003: Games that don't work

## Problem

The list offers games the core marks as not working. Of the 14 found, 8 don't start, 2 crash and 4 run in some way:
`8ballact`, `aceattac`, `ckong`, `dockman`, `downtown`, `dsoccr94`, `hunchbak`, `huncholy`, `maniacsq`, `mwalk`, `nob`,
`phoenix`, `thepit` and `tokio`.

## Cause

`find_games()` only leaves out BIOSes (`xsdk/menu.cpp:156`).

## What to do

Skip the drivers for which `BurnDrvIsWorking()` is false. Log how many were skipped.

`neogeo` is marked as working but doesn't start: it's the Neo Geo's BIOS. Skip it too if it reaches the list.

## Done when

- [x] None of the 14 is in the list or in its search, nor counted in its totals.
- [x] Every other game still is: on the full set of ROMs, the count goes down by exactly those skipped.

Checked on this machine: of 2,898 games with ROMs, the 14 and `neogeo` are skipped. On a console, `mwalk` and `nob` aren't listed.
