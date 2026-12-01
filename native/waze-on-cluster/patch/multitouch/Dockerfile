# SPDX-License-Identifier: MIT
# The payload's compiler (build.sh): clang 19 and lld 19 of Ubuntu 24.04,
# x86-64, and gcc for the harness. MareXcodemaster published no build steps;
# clang 19 -Os is the nearest found to his shipped bytes (README.md).
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends clang-19 lld-19 llvm-19 gcc libc6-dev \
    && rm -rf /var/lib/apt/lists/*
