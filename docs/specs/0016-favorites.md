# 0016: Favorite games

## Problem

Finding the few games one plays means searching or going through the whole list every time.

## What to do

- B on the list marks the chosen game as a favorite, or unmarks it. B does nothing there today.
- Mark favorites on their rows.
- Add a "Favorites" tab after "All", reached with LB and RB, and offered by the filters as a system is. It's hidden
  while there are none.
- Keep them in `favorites.txt` beside the `.xex`, one driver name on each line. Keep the names of games whose `.zip`
  isn't there, so they come back with it.
- Write the file to another name first and rename it, so that switching the console off doesn't lose the list.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`, and the button to the list's footer and the README. Check that the
  footer still fits in Spanish.

Among the filters' systems, "Favorites" stays with 0 games while there are none, as other systems do.

## Done when

- [ ] Favorites are still there after closing the program and after Back rescans.
- [ ] Unmarking the last one from the Favorites tab goes back to "All".
- [ ] Without the file, or with a damaged one, the program starts as today.
