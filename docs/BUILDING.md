# Building

You need Docker and a checkout of [xSDK](https://github.com/xenosworks/xsdk). The first build also makes the toolchain,
so it takes much longer.

```bash
XSDK_DIR=/path/to/xsdk bash xsdk/build.sh
```

The result is `xsdk/build/FBANextPlus.xex`.
