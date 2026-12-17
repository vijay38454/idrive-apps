# The multitouch payload's source

`multitouch.c` and `payload.ld` are MareXcodemaster's, from
[idrive7-carplay-multitouch](https://github.com/MareXcodemaster/idrive7-carplay-multitouch)
as cloned from robertnisipeanu/idrive7-carplay-multitouch at commit ab1d07e
(`patch/`), MIT, notice below. `../multitouch.js` holds the bytes built from
them (`PAYLOAD`), which libwocpatch.so maps into CarPlay (PATCH.md
"Multitouch"). Changes here are listed in the waze-on-cluster CHANGELOG.

## Build

He published no build steps. `build.sh` builds the payload in Docker
(`Dockerfile`: Ubuntu 24.04, clang 19 -Os, lld 19; `compiler.txt` beside the
output has the exact version and flags) and `update.js` writes its bytes,
its length, its SHA-256 and the two jumps into it (mt-report to `mt_report`,
mt-register to `mt_register`) into `../multitouch.js`, from the built ELF's
symbols:

    sh patch/multitouch/build.sh
    node patch/multitouch/update.js build/multitouch

clang 19 does not give his shipped bytes exactly (they match to offset
0x185: clang 19 writes his 13-byte clear in `make_report` as stores, his
build kept the loop). So the proof that it is his code is by behaviour: his
shipped bytes and the clang 19 build of his unchanged source send the same
reports in the harness on every sequence in it.

## Harness

`harness.c` runs the built bytes (x86-64, the bytes that ship) on recorded
touch sequences: a tap and a drag, a plain pinch with both ups, the car's
sequence where the display drops a lifted finger without its up, a finger
renumbered by the display, and an empty event. Three more are events the car
recorded where the display left the last lift out and the next touch (gesture
2) came while its slot was still held: the held finger must go up where it
was, in a report of its own, before the new one is down where it lands. The
same for one of two fingers; and a finger held still, which sends no events,
must stay one touch when it moves again (gesture 0).

    build/multitouch/harness build/multitouch/payload.bin <mt_report> <mt_metrics> check

(the offsets from `build/multitouch/payload.sym`; in Docker, built by
`build.sh`; `make test-multitouch` does both).

## Licence

    MIT License

    Copyright (c) 2026 MareXcodemaster and contributors

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in all
    copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
    SOFTWARE.

The build script, the Dockerfile, `update.js`, `harness.c` and the change to
`mt_report` that lets go of a finger the display dropped or that a new touch
replaces are also MIT,
Copyright (c) 2026 the idrive-apps contributors.
