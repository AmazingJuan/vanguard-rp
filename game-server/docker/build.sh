#!/bin/sh
# Compiles the component and runs the C++ tests, inside the toolchain image. What did not change comes
# from ccache, which compares contents: a fresh checkout or another branch does not compile everything again.
set -eu
export CCACHE_DIR=/ccache CCACHE_MAXSIZE=1G
ccache --zero-stats >/dev/null
cmake -G Ninja -S /src/game-server -B /build -DCMAKE_BUILD_TYPE=Release -DBUILD_COMPONENT=ON \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --build /build
ctest --test-dir /build --output-on-failure -j "$(nproc)"
ccache --show-stats
