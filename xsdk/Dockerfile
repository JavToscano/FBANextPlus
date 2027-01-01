# xSDK's toolchain on Debian 13; the build context is an xSDK checkout (xsdk/build.sh).
FROM debian:13
RUN apt-get update && apt-get install -y --no-install-recommends build-essential bison flex texinfo \
    libgmp-dev libmpfr-dev libmpc-dev curl ca-certificates xz-utils patch python3 cmake ninja-build git
COPY tools/toolchain /tmp/toolchain
RUN PREFIX=/opt/xsdk-gcc WORK=/tmp/work bash /tmp/toolchain/build.sh && rm -rf /tmp/work
# The shader compiler, as xSDK's docs/GETTING_STARTED.md builds it.
RUN git clone -q --depth 1 --branch xenon https://github.com/xenosworks/glslang-xenon.git /tmp/glslang \
    && cd /tmp/glslang && python3 update_glslang_sources.py \
    && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_OPT=ON -DSPIRV_SKIP_EXECUTABLES=ON \
        -DGLSLANG_TESTS=OFF \
    && cmake --build build && cp build/StandAlone/glslang /opt/xsdk-gcc/bin/ && rm -rf /tmp/glslang
