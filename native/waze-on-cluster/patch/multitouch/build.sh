#!/bin/sh
# SPDX-License-Identifier: MIT
# Builds the multitouch payload (multitouch.c, payload.ld) and its harness, in
# Docker (Dockerfile: Ubuntu 24.04, clang 19, lld 19), into <out> (default
# build/multitouch):
#   payload.bin   the bytes libwocpatch.so maps at VADDR: .text to the end of
#                 .bss, the zeros of .bss included
#   payload.sym   "mt_report <offset>", "mt_register <offset>",
#                 "mt_metrics <offset>", "length <bytes>", from the ELF's
#                 symbols and sections (update.js writes them into
#                 multitouch.js)
#   compiler.txt  the compiler's version and the flags
#   harness       harness.c, x86-64
# With "check", the harness then runs on payload.bin in check mode (fails the build on a failed case).
# Usage (in native/waze-on-cluster): sh patch/multitouch/build.sh [<source.c>] [<out>] [check]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
woc=$(cd "$here/../.." && pwd)
src=${1:-patch/multitouch/multitouch.c}
out=${2:-build/multitouch}
mode=${3:-}
image=woc-multitouch-build:$(cksum < "$here/Dockerfile" | cut -d' ' -f1)
docker image inspect "$image" >/dev/null 2>&1 || docker build --platform linux/amd64 -t "$image" "$here"
mkdir -p "$woc/$out"
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -v "$woc:/w" -w /w "$image" sh -euc '
src=$1 out=$2 mode=$3
FLAGS="--target=x86_64-linux-gnu -Os -fno-omit-frame-pointer -ffreestanding -fno-stack-protector -fno-asynchronous-unwind-tables -fPIC -DPAYLOAD_VADDR=0x560000"
clang-19 $FLAGS -c "$src" -o "$out/payload.o"
ld.lld-19 -T patch/multitouch/payload.ld --defsym=PAYLOAD_ADDRESS=0x560000 -o "$out/payload.elf" "$out/payload.o"
llvm-objcopy-19 -O binary "$out/payload.elf" "$out/payload.raw"
{ clang-19 --version | head -1; echo "clang-19 $FLAGS"; echo "ld.lld-19 -T payload.ld --defsym=PAYLOAD_ADDRESS=0x560000"; } > "$out/compiler.txt"
sym() { llvm-nm-19 "$out/payload.elf" | awk -v s="$1" "\$3 == s { print \$1 }"; }
base=$(sym payload_anchor)
end=$(llvm-readelf-19 -S -W "$out/payload.elf" | awk "{ for (i = 1; i < NF; i++) if (\$i == \".bss\") print \$(i + 2), \$(i + 4) }")
len=$(printf "%d" $(( 0x${end% *} + 0x${end#* } - 0x$base )))
raw=$(wc -c < "$out/payload.raw")
[ "$raw" -le "$len" ] || { echo "payload.raw longer than its image" >&2; exit 1; }
{ cat "$out/payload.raw"; head -c $((len - raw)) /dev/zero; } > "$out/payload.bin"
{ for s in mt_report mt_register mt_metrics; do echo "$s $(( 0x$(sym $s) - 0x$base ))"; done; echo "length $len"; } > "$out/payload.sym"
gcc -std=gnu99 -O2 -Wall -Wextra -Werror -o "$out/harness" patch/multitouch/harness.c
cat "$out/compiler.txt" "$out/payload.sym"
if [ "$mode" = check ]; then
  set -- $(cat "$out/payload.sym")
  "$out/harness" "$out/payload.bin" "$2" "$6" check
fi
' sh "$src" "$out" "$mode"
