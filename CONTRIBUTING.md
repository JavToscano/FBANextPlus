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

You need Docker, a checkout of [xSDK](https://github.com/xenosworks/xsdk) and, beside it, checkouts of
[mbedtls-xenon](https://github.com/xenosworks/mbedtls-xenon), with its submodule, and
[curl-xenon](https://github.com/xenosworks/curl-xenon):

```bash
git clone --recurse-submodules https://github.com/xenosworks/mbedtls-xenon
git clone https://github.com/xenosworks/curl-xenon
```

The first build also makes the toolchain,
so it takes much longer.

```bash
XSDK_DIR=/path/to/xsdk bash xsdk/build.sh
```

The result is `xsdk/build/FBANextPlus.xex`.

The program is in `xsdk`, and the emulator in `src/burn` and `src/cpu`.

## Releasing

The program updates itself from the latest [release](https://github.com/JavToscano/FBANextPlus/releases), so each needs
a tag matching the version in `xsdk/CMakeLists.txt`, as in `v0.4`, and `FBANextPlus.xex` among its files. Attach
`src/license.txt`, `docs/third-party-licenses.txt` and the games' DAT too, which this writes to `xsdk/build`:

```bash
xsdk/dat/make.sh
```

## Testing

The test bench runs games without a console, in Docker. It's how to check a change to the emulator.

```bash
ROMS=/path/to/your/games bash xsdk/tests/run.sh -p pbobble d_kaneko16.cpp
```

Name games or driver files. Without any, it runs every game you have, which takes about 15 minutes for 2,900 of them on
a Mac with 10 cores. The first build takes a few minutes more.

Each game runs for 10 seconds with the emulator built twice: for the console's byte order, and for a PC's. The bench
then says which ones stop, where, and which look different in the two builds. That often means a byte order bug, but it
doesn't say which build is wrong: `-p` makes pictures of both, side by side, with the console's on the right.

To see what your change does to other games, compare with a run from before it:

```bash
ROMS=/path/to/your/games bash xsdk/tests/run.sh -o xsdk/build/before
```

Make your change, and then:

```bash
ROMS=/path/to/your/games bash xsdk/tests/run.sh -o xsdk/build/after -b xsdk/build/before
```

`-g` also finds games that read or write outside their memory. `-h` lists the other options.

The bench doesn't replace a console: it has no sound to hear nor controllers, and its times aren't the console's.

## Sending changes

1. Fork the repository and make a branch.
2. Run the test bench if you changed the emulator. Try your change on a console, and say in the pull request which games
   you tried.
3. Open the pull request, with one change in each.

Write code, comments, commits and pull requests in English. Start commit messages with their kind, as in
`fix: keep the treble when stretching sound`.

Don't include games, or anything from Microsoft's XDK. Contributions are under the project's
[license](src/license.txt), which allows no commercial use.
