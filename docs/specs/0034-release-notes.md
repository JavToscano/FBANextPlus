# 0034: Show what's new before updating

## Problem

The update screen gives the new version's number and nothing about it.

## What to do

- Show the release's notes (`body` in GitHub's answer) on the screen that asks to download, as plain text: wrapped,
  without Markdown's marks, and cut where it doesn't fit.
- Characters the fonts don't have are left out.
- Write each release's notes short enough to be read there.

## Done when

- [ ] On a console, updating from an older version shows the new one's notes.
- [ ] Long or empty notes leave the screen usable.
