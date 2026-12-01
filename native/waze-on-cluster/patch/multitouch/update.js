// SPDX-License-Identifier: MIT
'use strict';
/* update.js <build dir> — writes the payload build.sh built into
 * ../multitouch.js: PAYLOAD (its hex), PAYLOAD_SHA256, PAYLOAD_LENGTH,
 * METRICS (mt_metrics' address) and the patched bytes of the two edits (a
 * jmp from mt-report's site to mt_report, a call from mt-register's site to
 * mt_register), every one from payload.bin and payload.sym, never by hand.
 * The stock bytes and the sites stay as they are. */
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const dir = process.argv[2];
if (!dir) { console.error('usage: node update.js <build dir>'); process.exit(2); }
const bin = fs.readFileSync(path.join(dir, 'payload.bin'));
const sym = {};
for (const l of fs.readFileSync(path.join(dir, 'payload.sym'), 'utf8').trim().split('\n')) { const [k, v] = l.split(' '); sym[k] = Number(v); }
if (sym.length !== bin.length) throw new Error('payload.bin is not payload.sym\'s length');
if (bin.slice(sym.mt_metrics, sym.mt_metrics + 8).toString('latin1') !== 'MGUMT01\0') throw new Error('mt_metrics does not start with its magic');

const file = path.join(__dirname, '..', 'multitouch.js');
let js = fs.readFileSync(file, 'utf8');
const VADDR = Number(/\nvar VADDR = (0x[0-9a-f]+);/.exec(js)[1]);
/* a 5-byte jmp (e9) or call (e8) at va to target */
function rel(op, va, target) {
    const b = Buffer.alloc(5); b[0] = op; b.writeInt32LE(target - (va + 5), 1); return b.toString('hex');
}
function swap(re, text) {
    if (!re.test(js)) throw new Error('multitouch.js: ' + re + ' not found');
    js = js.replace(re, text);
}
const hex = bin.toString('hex'), lines = [];
for (let i = 0; i < hex.length; i += 96) lines.push("    '" + hex.slice(i, i + 96) + "'");
swap(/var PAYLOAD = Buffer\.from\(\n[\s\S]*?\n    , 'hex'\);/, 'var PAYLOAD = Buffer.from(\n' + lines.join(' +\n') + '\n    , \'hex\');');
swap(/var PAYLOAD_SHA256 = '[0-9a-f]{64}';/, "var PAYLOAD_SHA256 = '" + crypto.createHash('sha256').update(bin).digest('hex') + "';");
swap(/var PAYLOAD_LENGTH = 0x[0-9a-f]+;/, 'var PAYLOAD_LENGTH = 0x' + bin.length.toString(16) + ';');
swap(/var METRICS = 0x[0-9a-f]+;/, 'var METRICS = 0x' + (VADDR + sym.mt_metrics).toString(16) + ';');
swap(/(name: 'mt-report', va: (0x[0-9a-f]+), stock: '[0-9a-f]{10}', patched: ')[0-9a-f]{10}'/,
    (m, a, va) => a + rel(0xe9, Number(va), VADDR + sym.mt_report) + "'");
swap(/(name: 'mt-register', va: (0x[0-9a-f]+), stock: '[0-9a-f]{10}', patched: ')[0-9a-f]{10}'/,
    (m, a, va) => a + rel(0xe8, Number(va), VADDR + sym.mt_register) + "'");
fs.writeFileSync(file, js);
console.log('multitouch.js: ' + bin.length + ' bytes, mt_report +0x' + sym.mt_report.toString(16) + ', mt_register +0x' +
    sym.mt_register.toString(16) + ', mt_metrics 0x' + (VADDR + sym.mt_metrics).toString(16));
