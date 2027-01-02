# Specs

Work found by reviewing FBANextPlus on 1 January 2027, at `38c8712`: every file of `xsdk`, and 2,896 games run for 600
frames each with the core built for both byte orders. None of it ran on a console. 0015 and later are features asked
for afterwards.

Each spec is one pull request, unless it says otherwise. Change its status here in that pull request.

| Spec | What | Kind | Needs | Status |
|---|---|---|---|---|
| [0001](0001-test-bench.md) | Test bench that runs every game without a console | Tool | | Done |
| [0002](0002-failed-starts.md) | A game that can't start mustn't crash the program | Bug, ours | | Done |
| [0003](0003-not-working-games.md) | Leave games that don't work out of the list | Bug, ours | | Done |
| [0004](0004-silent-games.md) | Silence for games without emulated sound | Bug, ours | | Done |
| [0005](0005-any-controller.md) | Play with a controller in any position | Bug, ours | | Done |
| [0006](0006-crashing-games.md) | Games that crash or write outside their memory | Bug, inherited | 0001 | Done |
| [0007](0007-undefined-behavior.md) | Colors and memory that are right only by luck | Bug, inherited | 0001 | Done |
| [0008](0008-taito-graphics.md) | Taito F2 and B graphics, 59 games | Bug, inherited | 0001 | Done |
| [0009](0009-kaneko-graphics.md) | Kaneko 16 graphics, 17 games | Bug, inherited | 0001 | Done |
| [0010](0010-other-boards-graphics.md) | Other boards' graphics, about 78 games | Bug, inherited | 0001 | Done |
| [0011](0011-analog-controls.md) | Wheels, guns and dials, 147 games | Feature | | Done |
| [0012](0012-frame-skipping.md) | Keep the speed of games that are too slow | Performance | | Done |
| [0013](0013-second-thread.md) | Draw and play sound on another core | Performance | 0012 | Done |
| [0014](0014-save-folders.md) | Keep scores and settings without preparing folders | Bug, ours | | Done |
| [0015](0015-pause.md) | Pause a game | Feature | | Done |
| [0016](0016-favorites.md) | Favorite games | Feature | | Done |
| [0017](0017-search-filters.md) | Filters in the search | Feature | | Done |
| [0018](0018-save-states.md) | Save states | Feature | 0001, 0015 | Done |
| [0019](0019-updates.md) | Updates from GitHub releases | Feature | A published release | Done |
| [0020](0020-gunforce-speed.md) | Gunforce below full speed | Performance | 0001 | Done |
| [0021](0021-jump-by-letter.md) | Jump by letter in the list | Feature | | Done |
| [0022](0022-states-of-other-drivers.md) | Save states for the other drivers | Bug, inherited | 0018 | To do |
| [0023](0023-recent-and-random.md) | Recent games and a random one | Feature |  | Done |
| [0024](0024-continue.md) | Continue where you left off | Feature | 0018 | Done |
| [0025](0025-game-options.md) | Game options (DIP switches) | Feature |  | Done |
| [0026](0026-buttons.md) | Change the buttons | Feature |  | Done |
| [0027](0027-picture.md) | Picture options | Feature |  | Done |
| [0028](0028-volume.md) | Volume for each game | Feature |  | Done |
| [0029](0029-cheats.md) | Cheats | Feature |  | Done |
| [0030](0030-more-arcade-games.md) | Arcade games that FB Neo has | Feature | 0001 | To do |
| [0031](0031-picture-filters.md) | AdvMAME filter and lighter scanlines | Feature | | Done |
| [0032](0032-incomplete-games.md) | Mark games with missing files | Feature | | To do |
| [0033](0033-dim-screen.md) | Dim the screen when idle | Feature | | To do |
| [0034](0034-release-notes.md) | What's new before updating | Feature | 0019 | To do |
| [0035](0035-play-time.md) | Time played and most played | Feature | | To do |
| [0036](0036-frame-counter.md) | Flashing sprites and 2nd Impact's widescreen | Bug, ours | 0001 | To do |
| [0037](0037-safe-continue.md) | "Continue" mustn't lose the game | Bug, ours | 0024 | To do |
| [0038](0038-game-memory.md) | Keep each game's own memory | Bug, ours | 0014 | To do |
| [0039](0039-small-fixes.md) | Small fixes | Bug, ours | | To do |
| [0040](0040-fewer-reads.md) | Read less from the disk in the menus | Performance | | To do |
| [0041](0041-background-scan.md) | Look for games without stopping the screen | Performance | | To do |
| [0042](0042-pause-lists.md) | Move faster in the pause screens | Feature | | To do |
| [0043](0043-lost-controller.md) | Pause when a controller is lost | Feature | 0015 | To do |
| [0044](0044-save-while-playing.md) | Save scores before the game ends | Feature | 0038 | To do |
| [0045](0045-modern-games.md) | Games from the late 1990s and 2000s | Feature | 0001, 0036 | To do |

"Inherited" means the code is FBANext's and unchanged here. FBANext itself probably has the same bug, which wasn't
checked.

## Order

1. 0002 to 0005: small, and they keep the program from crashing or getting stuck.
2. 0001, which the core's fixes are checked with.
3. 0006 and 0007, then 0008 to 0010, by number of games.
4. 0014, 0011, 0012 and 0013.
5. 0016, 0017 and 0021, which only touch the menu, then 0015, 0018 and 0019.
6. 0036, then 0022, 0037 and 0038, which fix what players can lose or see wrong.
7. 0039 and 0040, then 0041 before 0032. The rest in any order, with 0044 after 0038.
8. 0045 by stages, and 0030 alongside it. Both take many pull requests.

0002 to 0005 and 0011 to 0014 touch `main.cpp`, `input.cpp` or `menu.cpp`, as the new menu in `feat/modern-menu` does.
Start them from `main` once it's merged. Line numbers are those of `38c8712`. Those of 0036 to 0044, found in a
second review on 2 January 2027, are of `3315311`.

## Done, for every spec

- `xsdk/build.sh` builds without new warnings.
- Street Fighter II, Metal Slug, Marvel vs. Capcom, Street Fighter III 3rd Strike and 1941 still work on a console.
- The pull request says what was tried on a console, and what wasn't.
