# 0019: Updates from GitHub releases

## Problem

A new version has to be downloaded on a computer and copied to the console.

## Built with

- HTTPS: [mbedtls-xenon](https://github.com/xenosworks/mbedtls-xenon) at `591b04a` and
  [curl-xenon](https://github.com/xenosworks/curl-xenon) at `a6b70bd`, both under licenses that fit `src/license.txt`.
  Mozilla's certificates are inside the `.xex`.
- GitHub gives each release file's SHA-256, which the download is checked against.
- A running `.xex` can be renamed over and then started with `xsdk_launch`: xSDK's store updates itself that way.

Tried on a computer, against the real release: the check, the download, a wrong SHA-256, a cancelled download, a file
that can't be written, and the swap. The check and download run on their own thread, so the screen keeps showing.
On a console, a build calling itself 0.2 updated itself to the released 0.3. Closed without trying to unplug the cable
during a download.

## What to do

- Add "Check for updates" to the settings. Checking by itself at start is a setting, off unless turned on.
- Ask GitHub for the latest release. If it's newer, show its version and ask before downloading.
- Check the server's certificate. Say so if the console's clock makes that fail.
- Download to `FBANextPlus.part`, check its size and SHA-256 against the release's, then put it in the program's place,
  keeping the old one as `FBANextPlus.xex.previous`. Start the new one with `xsdk_launch`.
- Without a network, or on any error, say what happened and leave the program as it was.
- Show progress while downloading, and add the texts to `xsdk/lang/en.txt` and `es.txt`.

## Done when

- [x] On a console, an older version updates itself and starts as the new one.
- [ ] Pulling the network cable during the download leaves the old version working.
- [x] A download that doesn't match its SHA-256 isn't installed.
