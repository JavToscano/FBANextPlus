# 0015: Pause a game

## Problem

A game can't be paused, unless it has its own pause. Pressing both sticks in leaves it at once.

## What to do

- Pressing both sticks in pauses the game and shows a pause screen, with "Resume" and "Quit to the list". B also
  resumes.
- While paused, don't run the game, and stop its sound. Keep presenting an image on every refresh, as the menu does.
- On resuming, don't pass the buttons still held to the game, and don't count the time paused in the speed log.
- Draw the screen over the game's last image, darkened. Games with a vertical screen too.
- Any controller can pause and choose.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`, and update the loading screen's hint and the README's controls.

## Done when

- [ ] On a console, a game paused for ten minutes resumes where it was, with its sound and no freeze.
- [ ] "Quit to the list" leaves as both sticks did before.
- [ ] A vertical game shows the pause screen the right way up.
