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
 * renumbered by the display stays the same finger, a new touch (gesture 2)
 * first lets go of the held finger it replaces, and an up is sent where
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
var PAYLOAD_LENGTH = 0x84d;
var METRICS = 0x5607b0;
var PAYLOAD_SHA256 = '3a5c3032b23c8f04151e97d7adabdc799cf557f00a6e644b530d81917f4b32ad';
var PAYLOAD = Buffer.from(
    '4885ff0f94c04885f60f94c108c10f85d3040000554889e54157415641554154534883ec284989f64c8b4e104c2b4e08' +
    '0f82a304000048b9abaaaaaaaaaaaaaa4c89c848f7e148c1c80248b955555555555555154839c80f97c04981f98c0100' +
    '000f93c108c10f856d0400004889fb4989d449c1ec0348393da3070000741b48891d9a07000031c088059a0700008805' +
    '9c07000088059e07000048ff051f0700004489254c070000b00131d2488d0dfd060000488d34524939d4760e488d14b5' +
    '0000000049035608eb0231d2488d34b14883c64831ff4885d27406448a043aeb034531c04488043e48ffc74883ff0c75' +
    'e5ba01000000a801b80000000075b48b05cb0600004939c47607448925bf0600000fb743408945c00fb743428945c449' +
    '83f90c4c894dd00f82f20000004983fc014c89e04883d000498b4e084883c10831d2be010000008339020f44d64883c1' +
    '0c48ffc875f185d20f84b70000004983fc014c89e04883d000b10131ff4c8d2dbc060000ba010000004889fe41807cf5' +
    '0000743548837dd00c723a498b7e08458a44f5024883c7084531c94989c2443847f87507833f02440f45ca4883c70c49' +
    'ffca75ea4585c9740c4885f6be0100000074b9eb1441c644f50100bf0100000031c94885f674a2eb05f6c10175374c8d' +
    '7db34c89ffe8fe0200004889df4c89fee863030000b00131c941807ccd0100750641c644cd0000b901000000a801b800' +
    '00000075e4488b4dd04883f90b773231d2b001488d0d060600004531ed803cd100740bc644d1010041bd01000000ba01' +
    '000000a801b80000000075e1e99b000000498b46084883c1f44883f90b77288378080277220fb615c40500000fb60dc5' +
    '05000001ca83fa01750d8a10488d35ad0500008854ce024983fc014c89e14883d1004531c0b201488d3592050000bf01' +
    '0000004531ed42803cc600742f468a54c6024531c94989c34989cf453813440f44cf4983c30c49ffcf75f04585c9750c' +
    '42c644c6010041bd0100000041b801000000f6c201ba0000000075ba48837dd00c0f8212010000498b46080fb70d0e05' +
    '0000894dc84983fc014983d4000fb70dfe040000894dcc488d3d120500004531c04b8d3440448b4cb0084183f9020f87' +
    'c90000004c8d14b041bbffffffff40b6014531ff42803cff00740c428a4cff02413a0a450f44df41bf0100000040f6c6' +
    '01be0000000075dc4585db780b4183f90175374489deeb784183f901747f803dab040000007411803daa04000000756d' +
    '41bb01000000eb034531db4489d9c604cf01418a32408874cf02410fb74a022b4dc0448b7dc84439f9440f42f985c9ba' +
    '00000000440f48fa4489de6644897cf704410fb74a042b4dc4448b55cc4439d1440f42d185c9440f48d266448954f706' +
    '4183f9010f9544f701450f44e949ffc04d39e00f8518ffffff4c8d65b34c89e7e8d30000004889df4c89e6e838010000' +
    '4585ed4c8b7dd07441b00131d2488d0dfc030000803cd100740b807cd101007504c604d100ba01000000a801b8000000' +
    '0075e14c8d65b34c89e7e8890000004889df4c89e6e8ee00000031f6b101488d15bb03000031c0803cf200740b807cf2' +
    '0100400f95c6eb0231f6400fb6f601f0be01000000f6c101b90000000075d83b054b0300007606890543030000890521' +
    '03000085c00f95434a4983ff0c721a498b460831c98a140888540b2048ffc14883f90c75f0c6432c014883c4285b415c' +
    '415d415e415f5dc3554889e548c70700000000c7470800000000c6470c00b00131d2488d0d27030000488d3412488d34' +
    '76448d420144880437803cd100740b807cd10100410f95c0eb034531c04488443701440fb744d1046644894437020fb7' +
    '54d1066689543704ba01000000a801b80000000075b35dc3554889e54156534889f30fb605bf02000031c94c8d35ce02' +
    '000031d2428a3432403a34130f45c148ffc24883fa0d75ec85c07550488b7f184885ff7447488b07b90c000000be0100' +
    '00004889daff90c000000089052702000048ff051002000031c0488d0def0100008a1403428814308854083048ffc048' +
    '83f80d75ecc6054c020000015b415e5dc3554889e54157415641554154534881ecc80000008b45184c8d1d01faffff49' +
    '81c3306eccff83f8010f95c04885c9410f94c24108c20f852b0100004c8b11488b41084c29d04883f83e0f8517010000' +
    '4c895dc044894dd4488b4510488945c8450fb64a27450fb65a284489d8c1e0084409c8668905b6010000410fb65a3445' +
    '0fb672354489f0c1e00809d86689059f01000031c04c8d15e4000000468a3c104488bc0530ffffff48ffc04883f80675' +
    'ebb80600000041b4014c8d2dd00000004189c74531d2438d0417438a0c2a888c0530ffffff49ffc24983fa3f75e84688' +
    '8c3d59ffffff46889c3d5affffff42889c3d66ffffff4688b43d67ffffff438d041741f6c40141bc0000000075b2438d' +
    '0417478d0c1741ffc1c6840530ffffffc044890dd4000000488d8530ffffff488d8d18ffffff4889014a8d840d30ffff' +
    'ff4889410848894110448b4dd46a01ff75c8ff55c04881c4d80000005b415c415d415e415f5dc34881c4c80000005b41' +
    '5c415d415e415f5d41ffe30000000000050d0904a10100000000000000000000050d0922a102050d0938750895018102' +
    '09331500250175019501810275079501810105010930150026ff7f7510950181020931150026ff7f751095018102c000' +
    '4d47554d54303100010000000c0000000000000000000000000000000000000000000000000000000000000000000000' +
    '000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000' +
    '8007d0020000000000000000000000000000000000000000000000000000000000000000000000000000000000000000' +
    '00000000000000000000000000'
    , 'hex');
var EDITS = [
    { name: 'mt-report', va: 0x9f9a0, stock: '4156415541', patched: 'e95b064c00' },
    { name: 'mt-register', va: 0x20d0c9, stock: 'e8629d0100', patched: 'e813353500' },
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
