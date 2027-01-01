# xSDK's toolchain on Debian 13; the build context is an xSDK checkout (xsdk/build.sh).
FROM debian:13
RUN apt-get update && apt-get install -y --no-install-recommends build-essential bison flex texinfo \
    libgmp-dev libmpfr-dev libmpc-dev curl ca-certificates xz-utils patch python3 cmake ninja-build git
COPY tools/toolchain /tmp/toolchain
RUN PREFIX=/opt/xsdk-gcc WORK=/tmp/work bash /tmp/toolchain/build.sh && rm -rf /tmp/work
