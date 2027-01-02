# AGENTS.md

## Language

Everything in this repository is written in English: commit messages, branch names, pull requests, issues,
code, comments and documentation.

## Writing for users

The README and other text for users are for people who want to play. Keep them short: say what to press or do, without
describing how features work or listing their options.

## No AI attribution

Do not attribute anything in this repository to an AI or assistant:

- No `Co-Authored-By` trailer naming an assistant.
- No "Generated with ..." lines in commits, pull requests or issues.
- No mentions that something was written with AI in code, comments or documentation.

## The project

FBANextPlus is an unofficial fork of FBANext 0.2.97.31, the FB Alpha port for Xbox 360.
Goal: a faster interface and game search.

- The program in `xsdk/` builds with xSDK (`CONTRIBUTING.md`), using the emulator in `src/burn` and `src/cpu`.
- FBANext's original interface, which needs Microsoft's XDK, was removed. For reference, it's in `src/burner/xbox`
  and `src/intf` as of commit `5e304ad`.
- License: `src/license.txt`. No commercial use or donations, and changes must be published.
- Do not commit ROMs, XDK material or credentials.
- Keep the credits for Lantus, MagicSeb, Team FB Alpha and Final Burn.
