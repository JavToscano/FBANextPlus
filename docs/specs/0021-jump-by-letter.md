# 0021: Jump by letter in the list

## Problem

The list moves one row or one page at a time. Reaching a game in the middle of the alphabet among about 2,800 takes
many presses of LT or RT.

## What to do

- Left and right on the list jump to the first game of the previous or next letter. Names that start with anything
  else count as one group, `#`.
- Holding left or right keeps jumping, as it does now for up and down.
- Show the letter jumped to, large enough to read while holding the button.
- With the list sorted by year, jump to the previous or next year instead.
- Add the buttons to the list's footer and the README, and any texts to `xsdk/lang/en.txt` and `es.txt`. Check that
  the footer still fits in Spanish.

## Done when

- [ ] Right goes from any game to the first of the next letter, and left to the first of the previous one, wrapping at
      both ends.
- [ ] It works with a system chosen and with filters, over the games shown.
- [ ] Sorted by year, it moves between years.
- [ ] Up, down, LT, RT, LB and RB work as before.
