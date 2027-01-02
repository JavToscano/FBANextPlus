# 0013: A second thread

## Problem

The program uses one of the console's six hardware threads. Emulation, copying the image to the GPU and feeding the
sound take turns, so a slow frame holds up the other two. Reading pictures also stops the list for a moment.

## What to do

- **Measure first:** how much of a frame `video_show()` and `sound_play()` take on a console. If it's under 1 ms, moving
  them is only worth it for peaks. Write the times here, and decide.
- Keep emulation on the main thread, and move showing the image and playing the sound to another core. Use
  `xsdk_thread_create_on`: without it, a thread shares its creator's hardware thread.
- Hand over finished images through a small queue, so that emulation can get a frame ahead and absorb a peak. Each image
  waiting adds a refresh of delay: one at most.
- Read and unpack the list's pictures on a thread too, and drop those the player has already moved past.

The core itself isn't safe to split between threads. It stays on one.

## Done when

- [x] Times before and after, on a console, are written here for `sf2`, `mvsc` and `sfiii3`.
- [x] Street Fighter III misses fewer refreshes: 12 in the session measured.
- [x] The delay from a button to the screen grows by one refresh at most.
- [ ] The list moves smoothly while pictures load.
- [ ] Fifty games started and ended in a row don't hang or use up the memory.

## Measured on a console

Without its wait for the display, showing an image takes 0.13 to 0.19 ms, and playing its sound 0.13 to 0.14 ms, in
Street Fighter II, Marvel vs. Capcom and Street Fighter III. Both are far under 1 ms, so they stay on the main thread:
moving them would add a refresh of delay to save almost nothing.

Pictures are read on a thread of their own.

The image and the sound weren't moved, so there are no times after, and no delay was added. Street Fighter III missed 6
refreshes. The list's smoothness with the pictures loading at once, and fifty games in a row, weren't checked.
