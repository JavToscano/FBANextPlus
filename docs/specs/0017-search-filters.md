# 0017: Filters in the search

## Problem

The search looks through every game. Its results can't be narrowed by system, genre, players or clones.

## Cause

`find_results()` ignores the filters (`xsdk/menu.cpp`), and the search has no button to change them.

## What to do

- Make the search's results go through the same filters and sort order as the list.
- LB and RB change the system from the search, as on the list.
- Back opens the filters from the search, and closing them returns to it, with what was typed.
- Show which filters are on, and say so when they hide every result.
- Picking a result no longer drops the filters, as it's always among those the list shows.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`, and the buttons to the search's footer and the README.

## Done when

- [ ] Typing "street" with the system on CPS2 shows only CPS2 games.
- [ ] Changing a filter updates the results without typing again.
- [ ] With no filters on, the search finds what it finds today.
