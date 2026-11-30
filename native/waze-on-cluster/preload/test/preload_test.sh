#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Robert Nisipeanu
# libwocpatch.so against a test program (target.c): all or nothing, only the
# plan's program, the result file, the redirects. Run by `make test-preload` in the unit's
# toolchain image: preload_test.sh <libwocpatch.so> <target> <work dir>
set -eu
LIB=$1 BIN=$2 W=$3
mkdir -p "$W"
fails=0
ok() { echo "ok: $*"; }
bad() { echo "FAIL: $*"; fails=$((fails + 1)); }
id=$(readelf -n "$BIN" | sed -n 's/.*Build ID: *\([0-9a-f]*\).*/\1/p')
set -- $("$BIN" dump)
mva=$2 mstock=$3; ava=$5 astock=$6; tva=$8 tstock=$9; t2va=${11} t2stock=${12}
mpatched=$(printf 'patched message' | od -An -tx1 | tr -d ' \n')00
apatched=2a000000
plan() {   # plan <file> <build-id> <answer stock> [extra line]
    { echo "wocplan 1"; echo "build-id $2"
      echo "edit message $mva $mstock $mpatched"; echo "edit answer $ava $3 $apatched"
      [ -n "${4:-}" ] && echo "$4"; echo "end ${5:-2}"; } > "$1"
}
run() {   # run <plan> [args] -> stdout of the target; result in $W/result
    : > "$W/result"
    p=$1; shift
    WOC_PATCH_PLAN=$p WOC_PATCH_RESULT=$W/result LD_PRELOAD=$LIB "$BIN" "$@" 2> "$W/err"
}
stock="stock message!! 41414141"

plan "$W/p1" "$id" "$astock"
out=$(run "$W/p1")
[ "$out" = "patched message 2a
child" ] && ok "the plan's edits in .rodata and .text applied" || bad "applied: got '$out' $(cat "$W/err")"
grep -q '"applied":true,.*"edits":\["message","answer"\]' "$W/result" && ok "result: applied, both edits" || bad "result: $(cat "$W/result")"
grep -q '"pid":[1-9][0-9]*,' "$W/result" && grep -q 'applied 2 edits in memory' "$W/err" && ok "stderr says so" || bad "stderr: $(cat "$W/err")"

plan "$W/p2" 0000000000000000000000000000000000000000 "$astock"
out=$(run "$W/p2")
[ "$out" = "$stock
child" ] && [ ! -s "$W/result" ] && [ ! -s "$W/err" ] && ok "another program's plan: nothing, no result" || bad "other build: '$out' result '$(cat "$W/result")'"

plan "$W/p3" "$id" 00000000
out=$(run "$W/p3")
[ "$(echo "$out" | head -1)" = "$stock" ] && grep -q '"applied":false' "$W/result" && grep -q 'answer at .* does not read as' "$W/result" \
    && ok "one site not stock: nothing applied (the other site stays stock)" || bad "mismatch: '$out' $(cat "$W/result")"

plan "$W/p4" "$id" "$astock"; head -c -6 "$W/p4" > "$W/p4c"
out=$(run "$W/p4c")
[ "$(echo "$out" | head -1)" = "$stock" ] && [ ! -s "$W/result" ] && grep -q 'cut short\|not ended' "$W/err" && ok "a plan cut short: nothing, said on stderr, no result" || bad "cut short: $(cat "$W/result" "$W/err")"

plan "$W/p5" "$id" "$astock" "hook answer 1000 x"
out=$(run "$W/p5")
[ "$(echo "$out" | head -1)" = "$stock" ] && grep -q 'unknown line kind' "$W/err" && ok "a kind this library does not know: nothing" || bad "unknown kind: $(cat "$W/result")"

plan "$W/p6" "$id" "$astock" "" 3
out=$(run "$W/p6")
[ "$(echo "$out" | head -1)" = "$stock" ] && grep -q 'its end says 3' "$W/err" && ok "an edit count that does not match: nothing" || bad "count: $(cat "$W/result")"

{ echo "wocplan 1"; echo "build-id $id"; echo "edit far ffffff00 00 01"; echo "end 1"; } > "$W/p7"
out=$(run "$W/p7")
[ "$(echo "$out" | head -1)" = "$stock" ] && grep -q 'not in a loaded part' "$W/result" && ok "an address outside the program: nothing" || bad "outside: $(cat "$W/result")"

{ echo "wocplan 1"; echo "build-id $id"; echo "edit wrap ffffffffffffffff 0000 0101"; echo "end 1"; } > "$W/p7b"
out=$(run "$W/p7b")
[ "$(echo "$out" | head -1)" = "$stock" ] && grep -q 'address overflow' "$W/result" && ok "an address that overflows vaddr+len: nothing" || bad "overflow: $(cat "$W/result")"

out=$(WOC_PATCH_PLAN=$W/none WOC_PATCH_RESULT=$W/result LD_PRELOAD=$LIB "$BIN" 2>/dev/null)
[ "$(echo "$out" | head -1)" = "$stock" ] && ok "no plan file: stock" || bad "no plan: $out"

out=$(LD_PRELOAD=$LIB "$BIN" 2>&1)
[ "$out" = "$stock
child" ] && ok "no WOC_PATCH_PLAN: stock, silent" || bad "unarmed: $out"

# Another library's thread, started before ours (libdlt's in carplay): applied.
THR=$(dirname "$BIN")/libthread.so
: > "$W/result"
out=$(WOC_PATCH_PLAN=$W/p1 WOC_PATCH_RESULT=$W/result LD_PRELOAD="$LIB $THR" "$BIN" 2>/dev/null)
[ "$(echo "$out" | head -1)" = "patched message 2a" ] && grep -q '"applied":true,"threads":2' "$W/result" \
    && ok "a thread another library started: applied, code pages kept executable" || bad "with a thread: '$out' $(cat "$W/result")"

# The test build that aborts once it has applied: the process ends with SIGABRT
# (an armed start that crashes, which boot recovery counts).
CRASH=$(dirname "$LIB")/libwocpatch-crash.so
: > "$W/result"
WOC_PATCH_PLAN=$W/p1 WOC_PATCH_RESULT=$W/result LD_PRELOAD=$CRASH "$BIN" >/dev/null 2>&1 && rc=0 || rc=$?
[ "$rc" -eq 134 ] && grep -q '"applied":true' "$W/result" && ok "the crash test build applies, then aborts" || bad "crash build: rc $rc $(cat "$W/result")"

# The result file is never created by the library.
rm -f "$W/result"
WOC_PATCH_PLAN=$W/p1 WOC_PATCH_RESULT=$W/result LD_PRELOAD=$LIB "$BIN" >/dev/null 2>&1
[ ! -e "$W/result" ] && ok "a missing result file is not created" || bad "result created"

# A plan's redirect: once applied, a read of <from> opens <to>, by fopen,
# open and openat alike; a write opens <from> itself. Not applied (a site
# not stock), or in another program, nothing is redirected.
echo "the original" > "$W/from"; echo "the copy" > "$W/to"
plan "$W/p8" "$id" "$astock" "redirect $W/from $W/to"
out=$(run "$W/p8" read "$W/from")
[ "$out" = "patched message 2a
fopen the copy
open the copy
openat the copy
write itself" ] && grep -q '"applied":true' "$W/result" && ok "redirect: reads open the copy once applied, writes the file itself" || bad "redirect: '$out' $(cat "$W/err")"
plan "$W/p9" "$id" 00000000 "redirect $W/from $W/to"
out=$(run "$W/p9" read "$W/from")
[ "$out" = "$stock
fopen the original
open the original
openat the original
write itself" ] && grep -q '"applied":false' "$W/result" && ok "redirect: nothing redirected when the edits are not applied" || bad "redirect, not applied: '$out'"
plan "$W/p10" 0000000000000000000000000000000000000000 "$astock" "redirect $W/from $W/to"
out=$(run "$W/p10" read "$W/from")
[ "$(echo "$out" | sed -n 2p)" = "fopen the original" ] && ok "redirect: another program's plan redirects nothing" || bad "redirect, other build: '$out'"
out=$(run "$W/p8" read "$W/to")
[ "$(echo "$out" | sed -n 2p)" = "fopen the copy" ] && ok "redirect: other paths open as they are" || bad "redirect, other path: '$out'"
plan "$W/p13" "$id" "$astock" "redirect $W/from $W/missing"
out=$(run "$W/p13" read "$W/from")
[ "$out" = "patched message 2a
fopen the original
open the original
openat the original
write itself" ] && grep -q '"applied":true' "$W/result" && ok "redirect: a target that does not exist leaves the open as it is, errno too" || bad "redirect, no target: '$out'"
plan "$W/p11" "$id" "$astock" "redirect from $W/to"
out=$(run "$W/p11" read "$W/from")
[ "$(echo "$out" | sed -n 2p)" = "fopen the original" ] && grep -q 'bad redirect line' "$W/err" && ok "redirect: a relative path refuses the plan" || bad "redirect, relative: '$out' $(cat "$W/err")"

# std::ifstream, as aapd reads its configuration: redirected too. The plan
# names the test program's ELF header, unchanged, as its one edit.
IFS_BIN=$(dirname "$BIN")/ifstream
ifs_id=$(readelf -n "$IFS_BIN" | sed -n 's/.*Build ID: *\([0-9a-f]*\).*/\1/p')
{ echo "wocplan 1"; echo "build-id $ifs_id"; echo "edit header 0 7f454c46 7f454c46"; echo "redirect $W/from $W/to"; echo "end 1"; } > "$W/p12"
: > "$W/result"
out=$(WOC_PATCH_PLAN=$W/p12 WOC_PATCH_RESULT=$W/result LD_PRELOAD=$LIB "$IFS_BIN" "$W/from" 2> "$W/err")
[ "$out" = "ifstream the copy" ] && grep -q '"applied":true' "$W/result" && ok "redirect: std::ifstream reads the copy" || bad "ifstream: '$out' $(cat "$W/err" "$W/result")"

# The plan's option (PATCH.md "Multitouch"), as carplay's multitouch: a
# payload mapped at base + 0x400000 and two edits that jump into it (touch()
# then returns 2b, touch2() 2c), applied only while its switch file says
# "multitouch = 1", with the plan's edits, every one or none.
PVA=400000 PAYLOAD=b82b000000c30000b82c000000c3
jmp() {   # jmp <site vaddr hex> <offset in the payload>: e9 and its rel32, little-endian
    r=$(( 0x$PVA + $2 - (0x$1 + 5) ))
    printf 'e9%02x%02x%02x%02x' $((r & 255)) $((r >> 8 & 255)) $((r >> 16 & 255)) $((r >> 24 & 255))
}
oplan() {   # oplan <file> <touch stock> [payload vaddr]
    { echo "wocplan 1"; echo "build-id $id"
      echo "edit message $mva $mstock $mpatched"; echo "edit answer $ava $astock $apatched"
      echo "option multitouch $W/features.conf"
      echo "option-map multitouch mt-payload ${3:-$PVA} $PAYLOAD"
      echo "option-edit multitouch mt-report $tva $2 $(jmp "$tva" 0)"
      echo "option-edit multitouch mt-register $t2va $t2stock $(jmp "$t2va" 8)"
      echo "end 4"; } > "$1"
}
PLAIN="patched message 2a 42424242 43434343 payload none"
TOUCHED="patched message 2a 2b 2c payload rwxp"
STOCK="$stock 42424242 43434343 payload none"
EDITS='"edits":\["message","answer"\]'
out=$(run "$W/p1" touch)
[ "$out" = "$PLAIN" ] && ok "touch: the plan without the option" || bad "plain: '$out'"
oplan "$W/o1" "$tstock"
rm -rf "$W/features.conf"
out=$(run "$W/o1" touch)
[ "$out" = "$PLAIN" ] && grep -q "\"applied\":true,.*$EDITS,\"options\":{\"multitouch\":\"off\"}" "$W/result" && grep -q 'applied 2 edits in memory$' "$W/err" \
    && ok "option, no switch file: off; the plan's edits only, as without the option" || bad "no switch: '$out' $(cat "$W/result")"
printf 'always_packed = 1\nmultitouch = 0\n' > "$W/features.conf"
out=$(run "$W/o1" touch)
[ "$out" = "$PLAIN" ] && grep -q "$EDITS,\"options\":{\"multitouch\":\"off\"}" "$W/result" && ok "option, switch 0: off, the plan's edits only" || bad "switch 0: '$out' $(cat "$W/result")"
printf '# two fingers\nalways_packed = 1\n  multitouch =  1 \n' > "$W/features.conf"
out=$(run "$W/o1" touch)
[ "$out" = "$TOUCHED" ] && grep -q '"applied":true,.*"edits":\["message","answer","mt-report","mt-register","mt-payload"\],"options":{"multitouch":"applied"}' "$W/result" \
    && grep -q 'applied 4 edits in memory (multitouch on)' "$W/err" && ok "option, switch 1: the payload mapped, its two edits and the plan's applied" || bad "switch 1: '$out' $(cat "$W/result" "$W/err")"
oplan "$W/o2" 00000000aa
out=$(run "$W/o2" touch)
[ "$out" = "$PLAIN" ] && grep -q "\"applied\":true,.*$EDITS,\"options\":{\"multitouch\":\"not applied (mt-report at .* does not read as" "$W/result" \
    && ok "option on, one of its sites not stock: the plan's edits applied as with it off, none of the option, no payload" || bad "option mismatch: '$out' $(cat "$W/result")"
oplan "$W/o3" "$tstock" 1000
out=$(run "$W/o3" touch)
[ "$out" = "$PLAIN" ] && grep -q '"multitouch":"not applied (mt-payload: 0x1000 is not after the program)"' "$W/result" && ok "option on, a payload address inside the program: the plan's edits only" || bad "payload inside: '$out' $(cat "$W/result")"
# Its payload's address taken (a page mapped there first, by a library
# loaded before ours): the plan's edits only.
oplan "$W/o5" "$tstock"
: > "$W/result"
out=$(WOC_PATCH_PLAN=$W/o5 WOC_PATCH_RESULT=$W/result LD_PRELOAD="$LIB $(dirname "$BIN")/libtake.so" "$BIN" touch 2> "$W/err")
PLAIN_TAKEN="patched message 2a 42424242 43434343 payload r--p"
[ "$out" = "$PLAIN_TAKEN" ] && grep -q '"multitouch":"not applied (mt-payload: 0x400000 ' "$W/result" && ok "option on, its payload's address taken: the plan's edits only" || bad "taken: '$out' $(cat "$W/result")"
sed "s/^edit answer $ava $astock /edit answer $ava 00000000 /" "$W/o1" > "$W/o6"
out=$(run "$W/o6" touch)
[ "$out" = "$STOCK" ] && grep -q '"applied":false,.*"multitouch":"not applied (answer at' "$W/result" && ok "option on, one of the plan's own sites not stock: nothing applied" || bad "plan mismatch: '$out' $(cat "$W/result")"
oplan "$W/o4" "$tstock"; { grep -v '^end ' "$W/o4"; echo "end 2"; } > "$W/o4c"; mv "$W/o4c" "$W/o4"
out=$(run "$W/o4" touch)
[ "$out" = "$STOCK" ] && grep -q 'its end says 2' "$W/err" && ok "option: an end count without its edits refuses the plan" || bad "option count: '$out' $(cat "$W/err")"
echo "multitouch = 0" > "$W/features.conf"
out=$(run "$W/o1" touch)
[ "$out" = "$PLAIN" ] && ok "option switched off again: the next start has the plan's edits only" || bad "off again: '$out'"
rm -f "$W/features.conf"; mkdir "$W/features.conf"
out=$(run "$W/o1" touch)
[ "$out" = "$PLAIN" ] && grep -q '"options":{"multitouch":"off (.*features.conf: Is a directory)"}' "$W/result" && ok "option, a switch file that cannot be read: off, and why" || bad "unreadable switch: '$out' $(cat "$W/result")"
rmdir "$W/features.conf"

# Only the linker's own symbols (_init, _fini, the section bounds) and the
# open functions the redirects take.
OPENS='open|open64|openat|openat64|__open_2|__open64_2|__openat_2|__openat64_2|fopen|fopen64|freopen|freopen64'
nm -D --defined-only "$LIB" | grep -v -E " (__bss_start|_edata|_end|_init|_fini|$OPENS)\$" | grep -q . && bad "exports: $(nm -D --defined-only "$LIB")" || ok "exports the open functions only"
[ "$(nm -D --defined-only "$LIB" | grep -c -E " T ($OPENS)\$")" -eq 12 ] && ok "exports each open function" || bad "open functions: $(nm -D --defined-only "$LIB")"
[ $fails -eq 0 ] && echo "preload_test: all passed" || { echo "preload_test: $fails failed"; exit 1; }
