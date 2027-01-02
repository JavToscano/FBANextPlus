# 0019: Updates from GitHub releases

## Problem

A new version has to be downloaded on a computer and copied to the console.

## Before starting

- The repository has no releases yet, though the README tells players to download one. Publish them first, each with
  `FBANextPlus.xex` as its asset and a tag matching the version in `xsdk/CMakeLists.txt`.
- GitHub only answers over HTTPS. xsdk has sockets, but TLS comes from Mbed TLS, ported apart (mbedtls-xenon). Check
  that it builds with this program, and that its license fits.
- Try on a console whether a running `.xex` can be renamed or written over. The rest depends on it.

## Found so far

- A running `.xex` can be renamed over and then started with `xsdk_launch`: xSDK's store updated itself that way on a
  console (its `docs/HARDWARE.md`, "Launching, and the store updating itself").
- HTTPS has ports ready to link: [mbedtls-xenon](https://github.com/xenosworks/mbedtls-xenon) and
  [curl-xenon](https://github.com/xenosworks/curl-xenon), both run on a console. Their licenses still have to be
  checked against `src/license.txt`.
- curl brings no certificates: a `cacert.pem` goes beside the `.xex`, or inside it.

Nothing is built yet. It waits for two things: publishing a first release, and adding those libraries to the build.

## What to do

- Add "Check for updates" to the settings. Checking by itself at start is a setting, off unless turned on.
- Ask GitHub for the latest release. If it's newer, show its version and ask before downloading.
- Check the server's certificate. Say so if the console's clock makes that fail.
- Download to `FBANextPlus.part`, check its size and SHA-256 against the release's, then put it in the program's place,
  keeping the old one as `FBANextPlus.xex.previous`. Start the new one with `xsdk_launch`.
- Without a network, or on any error, say what happened and leave the program as it was.
- Show progress while downloading, and add the texts to `xsdk/lang/en.txt` and `es.txt`.

## Done when

- [ ] On a console, an older version updates itself and starts as the new one.
- [ ] Pulling the network cable during the download leaves the old version working.
- [ ] A download that doesn't match its SHA-256 isn't installed.
