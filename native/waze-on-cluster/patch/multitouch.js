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
 * PAYLOAD is the payload his patch/patch.json appends (built from his
 * patch/multitouch.c with patch/payload.ld at PAYLOAD_VADDR 0x560000): the
 * appended bytes from file offset 0x353000, the PT_LOAD his header edit
 * makes, 0x6ad bytes (the 784 bytes of file padding before it left out).
 * It is his code only: no byte of carplay. It finds carplay's base from
 * its own address, so it runs only at base + 0x560000 (VADDR), on pages
 * that are read, write and execute (its data shares the page with its
 * code). His header edit (offset 344) is not made: the library maps the
 * page itself.
 *
 * EDITS are his other two edits, at their virtual addresses (the same as
 * their file offsets in this build), with the bytes the build ships there:
 *   mt-report    the first five bytes of carplay's touch-event handler at
 *                0x9f9a0 become a jmp to mt_report (VADDR + 0), which
 *                sends a two-contact report in its place;
 *   mt-register  the call at 0x20d0c9 to the HID registration (0x226e30)
 *                calls mt_register (VADDR + 0x43b), which registers a
 *                two-contact touch descriptor in place of the single one.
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
var PAYLOAD_SHA256 = '6b1054ec4ba8583297db8907feecc601d62afa6c1697224504f14babe477d6de';
var PAYLOAD = Buffer.from(
    '4885ff0f94c04885f60f94c108c10f8534020000554889e54157415641554154534883ec284989f64c8b5e104c2b5e08' +
    '0f820402000048b9abaaaaaaaaaaaaaa4c89d848f7e148c1c80248b955555555555555154839c80f97c04981fb8c0100' +
    '000f93c108c10f85ce01000048c1ea0348393d09060000741b48893d0006000031c08805000600008805020600008805' +
    '0406000048ff05850500008915b3050000b00131f6488d0d640500004c8d04764839f2760e4a8d348500000000490376' +
    '08eb0231f64e8d14814983c2484531c04885f67406468a0c06eb034531c947880c0249ffc04983f80c75e5be01000000' +
    'a801b80000000075b38b05310500004839c276068915260500000fb747408945d048897dc00fb747428945d44c8d2d6d' +
    '05000041bf000000004c895dc84983fb0b0f871201000031f6b0014531ff488b4dc841807cf50000740c41c644f50100' +
    '41bf01000000be01000000a801b80000000075de4883f90c0f83db0000004c8d65b34c89e7e8cb010000488b5dc04889' +
    'df4c89e6e8290200004585ff743fb00131c941807ccd0000740e41807ccd0100750641c644cd0000b901000000a801b8' +
    '0000000075dc4c8d65b34c89e7e8830100004889df4c89e6e8e501000031d2b10131c0488b75c841807cd50000740b41' +
    '807cd501000f95c2eb0231d20fb6d201d0ba01000000f6c101b90000000075d73b054a04000076068905420400008905' +
    '2004000085c00f95434a4883fe0c721a498b460831c98a140888540b2048ffc14883f90c75f0c6432c014883c4285b41' +
    '5c415d415e415f5dc3498b7e08440fb7051b040000440fb70d150400004883fa014883d2004531d24b8d0452448b5c87' +
    '084183fb020f879c0000004c8d2487beffffffffb00131c941807ccd0000740c418a5ccd02413a1c240f44f1b9010000' +
    '00a801b80000000075de85f6785189f6410fb74424022b45d04439c04489c10f42c885c0bb000000000f48cb6641894c' +
    'f504410fb74424042b45d44439c84489c90f42c885c00f48cb6641894cf5064183fb01410f9544f501450f44fbeb1841' +
    '83fb017412803d8403000000741a803d8303000000741549ffc24939d20f8545ffffffe946feffff31f6eb05be010000' +
    '0041c644f50001418a0424418844f502e96bffffff554889e531c0c604070048ffc04883f80d75f3b00131d2488d0d2d' +
    '030000488d3412488d3476448d420144880437803cd100740b807cd10100410f95c0eb034531c04488443701440fb744' +
    'd1046644894437020fb754d1066689543704ba01000000a801b80000000075b35dc3554889e54156534889f30fb605c5' +
    '02000031c94c8d35d402000031d2428a3432403a34130f45c148ffc24883fa0d75ec85c07550488b7f184885ff744748' +
    '8b07b90c000000be010000004889daff90c000000089052d02000048ff051602000031c0488d0df50100008a14034288' +
    '14308854083048ffc04883f80d75ecc60552020000015b415e5dc3554889e54157415641554154534881ecc80000008b' +
    '45184c8d1da7fbffff4981c3306eccff83f8010f95c04885c9410f94c24108c20f852b0100004c8b11488b41084c29d0' +
    '4883f83e0f85170100004c895dc044894dd4488b4510488945c8450fb64a27450fb65a284489d8c1e0084409c8668905' +
    'bc010000410fb65a34450fb672354489f0c1e00809d8668905a501000031c04c8d15ea000000468a3c104488bc0530ff' +
    'ffff48ffc04883f80675ebb80600000041b4014c8d2dd60000004189c74531d2438d0417438a0c2a888c0530ffffff49' +
    'ffc24983fa3f75e846888c3d59ffffff46889c3d5affffff42889c3d66ffffff4688b43d67ffffff438d041741f6c401' +
    '41bc0000000075b2438d0417478d0c1741ffc1c6840530ffffffc044890dda000000488d8530ffffff488d8d18ffffff' +
    '4889014a8d840d30ffffff4889410848894110448b4dd46a01ff75c8ff55c04881c4d80000005b415c415d415e415f5d' +
    'c34881c4c80000005b415c415d415e415f5d41ffe30000000000000000000000050d0904a10100000000000000000000' +
    '050d0922a102050d093875089501810209331500250175019501810275079501810105010930150026ff7f7510950181' +
    '020931150026ff7f751095018102c0004d47554d54303100010000000c00000000000000000000000000000000000000' +
    '000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000' +
    '000000000000000000000000000000008007d00200000000000000000000000000000000000000000000000000000000' +
    '0000000000000000000000000000000000000000000000000000000000'
    , 'hex');
var EDITS = [
    { name: 'mt-report', va: 0x9f9a0, stock: '4156415541', patched: 'e95b064c00' },
    { name: 'mt-register', va: 0x20d0c9, stock: 'e8629d0100', patched: 'e86d333500' },
];
if (PAYLOAD.length !== 0x6ad || crypto.createHash('sha256').update(PAYLOAD).digest('hex') !== PAYLOAD_SHA256) throw new Error('multitouch.js: the payload is not his');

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

module.exports = { BUILD_ID: BUILD_ID, KEY: KEY, VADDR: VADDR, PAYLOAD: PAYLOAD, PAYLOAD_SHA256: PAYLOAD_SHA256, EDITS: EDITS, optionLines: optionLines };
