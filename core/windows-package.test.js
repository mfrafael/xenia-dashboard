// Xenia Dashboard - Tests of the Windows packages (tools/windows-packages.sh).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const crypto = require('node:crypto');
const { execFileSync } = require('node:child_process');

const root = path.join(__dirname, '..');

test('the installer and the portable are made, and the 1.x updater is told of the installer only', () => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-win-'));
  const nsis = path.join(folder, 'makensis'), out = path.join(folder, 'out');
  // Stands in for NSIS: writes what -DOUT= names.
  fs.writeFileSync(nsis, '#!/bin/sh\nfor a; do case $a in -DOUT=*) echo "made by $a" > "${a#-DOUT=}";; esac; done\n', { mode: 0o755 });
  execFileSync('bash', [path.join(root, 'tools', 'windows-packages.sh'), out], { env: { PATH: process.env.PATH, MAKENSIS: nsis } });
  const version = fs.readFileSync(path.join(root, 'VERSION'), 'utf8').trim();
  const setup = `Xenia-Dashboard-${version}-Setup.exe`;
  assert.ok(fs.existsSync(path.join(out, `Xenia-Dashboard-${version}-Portable.exe`)));
  const bytes = fs.readFileSync(path.join(out, setup));
  const sha = crypto.createHash('sha512').update(bytes).digest('base64');
  const yml = fs.readFileSync(path.join(out, 'latest.yml'), 'utf8');
  assert.ok(yml.startsWith(`version: ${version}\nfiles:\n  - url: ${setup}\n    sha512: ${sha}\n    size: ${bytes.length}\npath: ${setup}\nsha512: ${sha}\nreleaseDate: '`), yml);
  assert.ok(!yml.includes('Portable'));
});
