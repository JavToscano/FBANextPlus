# 0032: Mark games with missing files in the list

## Problem

A game whose `.zip` lacks files, or holds another version's, is listed like any other. It only shows when opened.

## What to do

- Compare each listed game's `.zip` files, its parent's and BIOS's included, with the ROMs its driver asks for, by CRC
  and name as loading does. Read only the `.zip` files' indexes.
- Mark the games that wouldn't start, and say which files are missing in their details.
- Keep the scan of a large collection fast: measure it on a console, and do it away from the thread that draws.

## Done when

- [ ] A game with a missing file is marked, and one that starts isn't.
- [ ] With 2,900 `.zip` files, the list shows as soon as before on a console.
