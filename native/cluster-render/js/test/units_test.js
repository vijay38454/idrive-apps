// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
'use strict';
/* Every service unit cluster-render and waze-on-cluster ship (each
 * component.json's units, sockets and timers aside; the *.service.d
 * drop-ins are the head unit's services) has LimitCORE=1: with a pipe
 * core_pattern the kernel skips the dump only at exactly 1, so a crash
 * restarts without writing a large core first. */
var assert = require('assert'), fs = require('fs'), path = require('path');

var native = path.join(__dirname, '..', '..', '..');
/* Not yet: the two oneshot boot checks (waze-on-cluster's own change). The
 * list must shrink when they get it. */
var NOT_YET = ['waze-on-cluster-boot.service', 'waze-on-cluster-aa-boot.service'];

function keys(file) {
    var out = {};
    fs.readFileSync(file, 'utf8').split('\n').forEach(function (l) {
        var m = /^([A-Za-z]+)=(.*)$/.exec(l);
        if (m) (out[m[1]] = out[m[1]] || []).push(m[2]);
    });
    return out;
}

var checked = 0;
['cluster-render', 'waze-on-cluster'].forEach(function (id) {
    var dir = path.join(native, id);
    var c = JSON.parse(fs.readFileSync(path.join(dir, 'component.json'), 'utf8'));
    c.units.filter(function (u) { return /\.service$/.test(u.name); }).forEach(function (u) {
        var k = keys(path.join(dir, u.from));
        if (NOT_YET.indexOf(u.name) >= 0) {
            assert(!k.LimitCORE, u.name + ' has LimitCORE now: take it off NOT_YET');
            return;
        }
        assert.deepStrictEqual(k.LimitCORE, ['1'], u.name + ' LimitCORE=1');
        checked++;
    });
});
assert(checked >= 7, 'every shipped service checked (' + checked + ')');
console.log('ok   LimitCORE=1 on every shipped service (' + checked + '), the two boot checks not yet');
