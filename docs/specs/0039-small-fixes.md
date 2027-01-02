# 0039: Small fixes

## What to do

| Problem | Where | Fix |
|---|---|---|
| Loading a state can read past its end, if a driver asks for more as it loads than as it saved: once `position` is past the size, the subtraction wraps | `xsdk/states.cpp:49` | Compare `position` with the size first |
| "Cancelling..." never shows during a download, only the percentage | `xsdk/update_screen.cpp:109` | Show the message once it's cancelled |
| Switching the console off while `settings.txt` is written can lose the settings | `menu_save_settings()`, `xsdk/menu.cpp:831` | Write to another name and rename it, as the favorites do |
| "Recent" is headed with the sort order, such as "Name (A-Z)", but goes by when games were played. Jumping by letter makes no sense in it either | `xsdk/screens.cpp:320`, `jump()` in `xsdk/menu.cpp` | Say that it's by last played, and don't jump or offer to |
| The test bench leaves `xsdk/tests/__pycache__` for git to find | `.gitignore` | Ignore it |

## Done when

- [ ] Cancelling a download says so at once.
- [ ] Settings are kept as before, and a leftover unfinished file does no harm.
- [ ] "Recent" says what its order is.
- [ ] `git status` is clean after running the bench.
