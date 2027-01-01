# Contributing

Bug reports, ideas and code are welcome.

## Reporting a problem

[Open an issue](https://github.com/JavToscano/FBANextPlus/issues) with:

- the game and its `.zip` file's name;
- what happened, and what you expected;
- `FBANextPlus.log`, from the program's folder on your console. It's replaced each time you open FBANextPlus, so copy
  it right after the problem.

Please don't attach or link to games.

## Building

You need Docker and a checkout of [xSDK](https://github.com/xenosworks/xsdk). The first build also makes the toolchain,
so it takes much longer.

```bash
XSDK_DIR=/path/to/xsdk bash xsdk/build.sh
```

The result is `xsdk/build/FBANextPlus.xex`.

The program is in `xsdk`, and the emulator in `src/burn` and `src/cpu`.

## Sending changes

1. Fork the repository and make a branch.
2. Try your change on a console, and say in the pull request which games you tried.
3. Open the pull request, with one change in each.

Write code, comments, commits and pull requests in English. Start commit messages with their kind, as in
`fix: keep the treble when stretching sound`.

Don't include games, or anything from Microsoft's XDK. Contributions are under the project's
[license](src/license.txt), which allows no commercial use.
