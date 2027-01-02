# 0040: Read less from the disk in the menus

## Problem

- Starting a game reads its two pictures again and waits for them, even when they're on screen.
- In the list, every button asks for the pictures again, such as marking a favorite, which doesn't change the game.
- The save and load screens open the four slots at each button. FBANext's files are read and unpacked whole each time.

## Cause

- `menu_show_loading()` always calls `request_pictures()` and waits (`xsdk/menu.cpp:1175`).
- `menu_choose()` asks for them whenever something is pressed (`xsdk/menu.cpp:1139`).
- `slots_screen()` calls `state_slot()` inside its loop (`xsdk/pause.cpp:127`).

## What to do

- Remember which game the pictures are of, those without any included. Ask only when it changes, and wait only if they
  haven't been read.
- Read the slots as the screen opens and after saving.
- Measure on a console how long a game takes to show its loading screen, before and after.

## Done when

- [ ] Starting a game whose pictures show reads none.
- [ ] Moving inside the save and load screens reads nothing.
- [ ] A game started before its pictures were read, or from the search, still shows its own.
- [ ] The times are written here.
