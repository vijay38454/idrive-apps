// SPDX-License-Identifier: GPL-3.0-or-later AND MIT
// Copyright (C) 2026 Robert Nisipeanu (this file's code)
// Copyright (c) 2026 MareXcodemaster and contributors (PAYLOAD, below)
'use strict';
/* multitouch.js — two-finger touch for CarPlay on the centre screen (pinch
 * and rotate in CarPlay maps), an option of the carplay plan, off unless
 * `multitouch = 1` is in features.conf (PATCH.md "Multitouch").
 *
 * Ported from "iDrive 7 CarPlay Multitouch" by MareXcodemaster
 * (https://github.com/MareXcodemaster/idrive7-carplay-multitouch, MIT),
 * as cloned from robertnisipeanu/idrive7-carplay-multitouch at commit
 * ab1d07e. His installer writes a patched copy of /usr/bin/carplay and a
 * systemd drop-in; here nothing is written to disk: libwocpatch.so maps his
 * payload into carplay's memory and makes his two code edits, with the
 * plan's edits, every one or none, only for the one build he made it for
 * and only while the switch is on.
 *
 * PAYLOAD is built from his patch/multitouch.c and patch/payload.ld at
 * PAYLOAD_VADDR 0x560000, kept in multitouch/ (multitouch/README.md: the
 * build, clang 19 -Os in Docker, and the harness), with one change in
 * mt_report: a finger the display drops from its list without its up is let
 * go (sent once not touching where it was last down), a lone finger
 * renumbered by the display stays the same finger, and an up is sent where
 * the finger was last down. multitouch/update.js writes PAYLOAD, its length
 * and SHA-256, METRICS and the two edits' jumps from the built ELF's
 * symbols. It is his code only: no byte of carplay. It finds carplay's base from
 * its own address, so it runs only at base + 0x560000 (VADDR), on pages
 * that are read, write and execute (its data shares the page with its
 * code). His header edit (offset 344) is not made: the library maps the
 * page itself.
 *
 * EDITS are his other two edits, at their virtual addresses (the same as
 * their file offsets in this build), with the bytes the build ships there:
 *   mt-report    the first five bytes of carplay's touch-event handler at
 *                0x9f9a0 become a jmp to mt_report, which sends a
 *                two-contact report in its place;
 *   mt-register  the call at 0x20d0c9 to the HID registration (0x226e30)
 *                calls mt_register, which registers a two-contact touch
 *                descriptor in place of the single one.
 * METRICS is the address of his counters (mt_metrics, "MGUMT01"), read on
 * the car at carplay's base + METRICS.
 * Tested by him with a wireless CarPlay box (Android), not with an iPhone.
 *
 * MIT licence of PAYLOAD (his LICENSE, in full):
 *
 *   MIT License
 *
 *   Copyright (c) 2026 MareXcodemaster and contributors
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 *
 * Node 8 on the unit. No dependencies.
 */
var crypto = require('crypto');
var path = require('path');

/* The one carplay build his patch is for (sha256 ddb33e33...3e50). */
var BUILD_ID = '5de62156575d737391ea42254e778a97dbbb51f8';
var KEY = 'multitouch';
var FEATURES = path.join(process.env.WOC_STATE_DIR || '/var/opt/waze-on-cluster', 'features.conf');
var VADDR = 0x560000;
var PAYLOAD_LENGTH = 0x73d;
var METRICS = 0x5606a0;
var PAYLOAD_SHA256 = 'e0827db14bcc511feb302b50769279161767d783335f153d6c630edb7424d12c';
var PAYLOAD = Buffer.from(
    '4885ff0f94c04885f60f94c108c10f85bb030000554889e54157415641554154534883ec284989f64c8b56104c2b5608' +
    '0f828b03000048b9abaaaaaaaaaaaaaa4c89d048f7e148c1c80248b955555555555555154839c80f97c04981fa8c0100' +
    '000f93c108c10f85550300004889fb48c1ea0348393d96060000741b48891d8d06000031c088058d06000088058f0600' +
    '0088059106000048ff0512060000891540060000b00131f6488d0df1050000488d3c764839f2760e488d34bd00000000' +
    '49037608eb0231f6488d3cb94883c7484531c04885f67406468a0c06eb034531c946880c0749ffc04983f80c75e5be01' +
    '000000a801b80000000075b38b05be0500004839c276068915b30500000fb743408945cc0fb743428945d04c8d2dfe05' +
    '00004983fa0b4c8955c0772e31c9b0014531ff41807ccd0000740c41c644cd010041bf01000000b901000000a801b800' +
    '00000075dee990000000498b7608498d42f44883f80b7722837e0802771c0fb60dab0500000fb605ac05000001c183f9' +
    '0175078a0e41884cc5024883fa014889d04883d0004531c940b70141b8010000004531ff43807ccd0000742d478a54cd' +
    '0231c94989f34989c4453813410f44c84983c30c49ffcc75f085c9750c43c644cd010041bf0100000041b90100000040' +
    'f6c701bf0000000075ba48837dc00c0f8204010000498b76080fb705000500008945d4440fb705f70400004883fa0148' +
    '83d2004531d24b8d0452448b5c86084183fb020f87c40000004c8d2486b8ffffffffb1014531c943807ccd0000740d43' +
    '8a7ccd02413a3c24410f44c141b901000000f6c101b90000000075db85c0780a4183fb01753689c0eb754183fb01747d' +
    '803da9040000007410803da804000000756bb801000000eb0231c089c141c644cd0001418a3c2441887ccd02410fb74c' +
    '24022b4dcc8b7dd439f90f42f985c941b900000000410f48f989c06641897cc504410fb74c24042b4dd04439c14489c7' +
    '0f42f985c9410f48f96641897cc5064183fb01410f9544c501450f44fb49ffc24939d20f851dffffff4c8d65b34c89e7' +
    'e8cb0000004889df4c89e6e8300100004585ff4c8b7dc0743fb00131c941807ccd0000740e41807ccd0100750641c644' +
    'cd0000b901000000a801b80000000075dc4c8d65b34c89e7e8830000004889df4c89e6e8e800000031d2b10131c04180' +
    '7cd50000740b41807cd501000f95c2eb0231d20fb6d201d0ba01000000f6c101b90000000075d73b0553030000760689' +
    '054b03000089052903000085c00f95434a4983ff0c721a498b460831c98a140888540b2048ffc14883f90c75f0c6432c' +
    '014883c4285b415c415d415e415f5dc3554889e548c70700000000c7470800000000c6470c00b00131d2488d0d2f0300' +
    '00488d3412488d3476448d420144880437803cd100740b807cd10100410f95c0eb034531c04488443701440fb744d104' +
    '6644894437020fb754d1066689543704ba01000000a801b80000000075b35dc3554889e54156534889f30fb605c70200' +
    '0031c94c8d35d602000031d2428a3432403a34130f45c148ffc24883fa0d75ec85c07550488b7f184885ff7447488b07' +
    'b90c000000be010000004889daff90c000000089052f02000048ff051802000031c0488d0df70100008a140342881430' +
    '8854083048ffc04883f80d75ecc60554020000015b415e5dc3554889e54157415641554154534881ecc80000008b4518' +
    '4c8d1d19fbffff4981c3306eccff83f8010f95c04885c9410f94c24108c20f852b0100004c8b11488b41084c29d04883' +
    'f83e0f85170100004c895dc044894dd4488b4510488945c8450fb64a27450fb65a284489d8c1e0084409c8668905be01' +
    '0000410fb65a34450fb672354489f0c1e00809d8668905a701000031c04c8d15ec000000468a3c104488bc0530ffffff' +
    '48ffc04883f80675ebb80600000041b4014c8d2dd80000004189c74531d2438d0417438a0c2a888c0530ffffff49ffc2' +
    '4983fa3f75e846888c3d59ffffff46889c3d5affffff42889c3d66ffffff4688b43d67ffffff438d041741f6c40141bc' +
    '0000000075b2438d0417478d0c1741ffc1c6840530ffffffc044890ddc000000488d8530ffffff488d8d18ffffff4889' +
    '014a8d840d30ffffff4889410848894110448b4dd46a01ff75c8ff55c04881c4d80000005b415c415d415e415f5dc348' +
    '81c4c80000005b415c415d415e415f5d41ffe300000000000000000000000000050d0904a10100000000000000000000' +
    '050d0922a102050d093875089501810209331500250175019501810275079501810105010930150026ff7f7510950181' +
    '020931150026ff7f751095018102c0004d47554d54303100010000000c00000000000000000000000000000000000000' +
    '000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000' +
    '000000000000000000000000000000008007d00200000000000000000000000000000000000000000000000000000000' +
    '0000000000000000000000000000000000000000000000000000000000'
    , 'hex');
var EDITS = [
    { name: 'mt-report', va: 0x9f9a0, stock: '4156415541', patched: 'e95b064c00' },
    { name: 'mt-register', va: 0x20d0c9, stock: 'e8629d0100', patched: 'e8fb333500' },
];
if (PAYLOAD.length !== PAYLOAD_LENGTH || crypto.createHash('sha256').update(PAYLOAD).digest('hex') !== PAYLOAD_SHA256) throw new Error('multitouch.js: the payload is not the built one');

/* The plan's option lines for the build `id` of `buf` (parsed as `elf`,
 * carplay_locate.js parseElf): the switch, the payload and the two edits,
 * { lines, edits (the option's edit count) }; none (lines []) for any other
 * build, or one whose bytes at the two sites are not the ones it ships. */
function optionLines(buf, elf, id) {
    var none = { lines: [], edits: 0 };
    if (id !== BUILD_ID || !elf.load) return none;
    for (var i = 0; i < EDITS.length; i++) {
        var e = EDITS[i], seg = elf.load.filter(function (s) { return e.va >= s.va && e.va + 5 <= s.va + s.size; })[0];
        if (!seg || !buf.slice(seg.off + e.va - seg.va, seg.off + e.va - seg.va + 5).equals(Buffer.from(e.stock, 'hex'))) return none;
    }
    var end = VADDR + PAYLOAD.length;
    if (elf.load.some(function (s) { return s.va < end && VADDR < s.va + s.size; })) return none;
    return {
        lines: ['option ' + KEY + ' ' + FEATURES, 'option-map ' + KEY + ' mt-payload ' + VADDR.toString(16) + ' ' + PAYLOAD.toString('hex')]
            .concat(EDITS.map(function (e) { return ['option-edit', KEY, e.name, e.va.toString(16), e.stock, e.patched].join(' '); })),
        edits: EDITS.length,
    };
}

module.exports = { BUILD_ID: BUILD_ID, KEY: KEY, VADDR: VADDR, PAYLOAD: PAYLOAD, PAYLOAD_SHA256: PAYLOAD_SHA256, METRICS: METRICS, EDITS: EDITS, optionLines: optionLines };
