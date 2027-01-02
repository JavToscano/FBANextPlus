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
| [0010](0010-other-boards-graphics.md) | Other boards' graphics, about 78 games | Bug, inherited | 0001 | Console test pending |
| [0011](0011-analog-controls.md) | Wheels, guns and dials, 147 games | Feature | | Console test pending |
| [0012](0012-frame-skipping.md) | Keep the speed of games that are too slow | Performance | | Done |
| [0013](0013-second-thread.md) | Draw and play sound on another core | Performance | 0012 | Done |
| [0014](0014-save-folders.md) | Keep scores and settings without preparing folders | Bug, ours | | Console test pending |
| [0015](0015-pause.md) | Pause a game | Feature | | Console test pending |
| [0016](0016-favorites.md) | Favorite games | Feature | | Console test pending |
| [0017](0017-search-filters.md) | Filters in the search | Feature | | Console test pending |
| [0018](0018-save-states.md) | Save states | Feature | 0001, 0015 | Console test pending |
| [0019](0019-updates.md) | Updates from GitHub releases | Feature | A published release | To do |
| [0020](0020-gunforce-speed.md) | Gunforce below full speed | Performance | 0001 | Console test pending |
| [0021](0021-jump-by-letter.md) | Jump by letter in the list | Feature | | Console test pending |
| [0022](0022-states-of-other-drivers.md) | Save states for the other drivers | Bug, inherited | 0018 | To do |
| [0023](0023-recent-and-random.md) | Recent games and a random one | Feature |  | Console test pending |
| [0024](0024-continue.md) | Continue where you left off | Feature | 0018 | Console test pending |
| [0025](0025-game-options.md) | Game options (DIP switches) | Feature |  | Console test pending |
| [0026](0026-buttons.md) | Change the buttons | Feature |  | Console test pending |
| [0027](0027-picture.md) | Picture options | Feature |  | Console test pending |
| [0028](0028-volume.md) | Volume for each game | Feature |  | Console test pending |
| [0029](0029-cheats.md) | Cheats | Feature |  | Console test pending |
| [0030](0030-more-arcade-games.md) | Arcade games that FB Neo has | Feature | 0001 | To do |

"Inherited" means the code is FBANext's and unchanged here. FBANext itself probably has the same bug, which wasn't
checked.

## Order

1. 0002 to 0005: small, and they keep the program from crashing or getting stuck.
2. 0001, which the core's fixes are checked with.
3. 0006 and 0007, then 0008 to 0010, by number of games.
4. 0014, 0011, 0012 and 0013.
5. 0016, 0017 and 0021, which only touch the menu, then 0015, 0018 and 0019.

0002 to 0005 and 0011 to 0014 touch `main.cpp`, `input.cpp` or `menu.cpp`, as the new menu in `feat/modern-menu` does.
Start them from `main` once it's merged. Line numbers are those of `38c8712`.

## Done, for every spec

- `xsdk/build.sh` builds without new warnings.
- Street Fighter II, Metal Slug, Marvel vs. Capcom, Street Fighter III 3rd Strike and 1941 still work on a console.
- The pull request says what was tried on a console, and what wasn't.
