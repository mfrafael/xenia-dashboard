// Xenia Dashboard - Tests of what the AppImage carries and where it keeps its
// files (app.sh, tools/appimage.sh).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');

const root = path.join(__dirname, '..');
const temp = () => fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-appimage-'));
const program = (file, text) => { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(file, text, { mode: 0o755 }); };

// The AppDir made with stand-ins for what is built or taken from the machine.
function appdir() {
  const folder = temp(), stand = path.join(folder, 'stand');
  program(path.join(stand, 'xenia_dashboard'), '#!/bin/sh\necho "data=$2" "xenia=$XD2_XENIA_DIR" "node=$XD2_NODE"\n');
  program(path.join(stand, 'node'), '#!/bin/sh\necho "$@" > "$(dirname "$2")/asked" 2>/dev/null\nmkdir -p "$2"; echo "$@" > "$2/asked"\n');
  fs.writeFileSync(path.join(stand, 'libSDL3.so.0'), 'library');
  execFileSync('bash', [path.join(root, 'tools', 'appimage.sh'), path.join(folder, 'out')], { env: { PATH: process.env.PATH,
    XD2_APPDIR_ONLY: '1', XD2_BINARY: path.join(stand, 'xenia_dashboard'), NODE_BIN: path.join(stand, 'node'), SDL3_LIB: path.join(stand, 'libSDL3.so.0') } });
  return { folder, dir: path.join(folder, 'out', 'AppDir') };
}
function start(dir, env) {
  execFileSync(path.join(dir, 'AppRun'), [], { env: { PATH: process.env.PATH, HUI_SCRIPT: '1', ...env } });
}

test('the AppDir has the app, its helper, node, SDL3 and the licences', () => {
  const { dir } = appdir();
  for (const file of ['AppRun', 'VERSION', 'build/app/xenia_dashboard', 'core/server.js', 'assets/icon.png', 'core/launch.js',
    'tools/previews.sh', 'node/bin/node', 'lib/libSDL3.so.0', 'xenia-dashboard.desktop', 'xenia-dashboard.png', 'LICENSE', 'THIRD_PARTY_NOTICES.md'])
    assert.ok(fs.existsSync(path.join(dir, file)), file);
  assert.ok(!fs.existsSync(path.join(dir, 'core/server.test.js')));
});

test('installed, it keeps its files in the user folder', () => {
  const { folder, dir } = appdir();
  const home = path.join(folder, 'home');
  start(dir, { HOME: home, APPIMAGE: path.join(folder, 'X.AppImage') });
  const data = path.join(home, '.local/share/xenia-dashboard-2');
  assert.match(fs.readFileSync(path.join(data, 'log.txt'), 'utf8'), new RegExp(`data=${data} xenia= node=${dir}/node/bin/node`));
  assert.ok(!fs.readFileSync(path.join(data, 'asked'), 'utf8').includes('Xenia Dashboard Data'));
});

test('beside a "Xenia Dashboard Data" folder it is portable, and reads the 1.x there', () => {
  const { folder, dir } = appdir();
  const portable = path.join(folder, 'stick', 'Xenia Dashboard Data');
  fs.mkdirSync(portable, { recursive: true });
  start(dir, { HOME: path.join(folder, 'home'), APPIMAGE: path.join(folder, 'stick', 'X.AppImage') });
  const data = path.join(portable, '2.0');
  assert.match(fs.readFileSync(path.join(data, 'log.txt'), 'utf8'), new RegExp(`data=${data} xenia=${portable}/xenia `));
  assert.ok(fs.readFileSync(path.join(data, 'asked'), 'utf8').includes(`${data} ${portable}`));
  assert.ok(!fs.existsSync(path.join(folder, 'home')));
});

// electron-updater runs the new AppImage, and waits for it, as the 1.x closes.
test('started only to be installed by the 1.x updater, it leaves at once', () => {
  const { folder, dir } = appdir();
  const home = path.join(folder, 'home');
  start(dir, { HOME: home, APPIMAGE: path.join(folder, 'X.AppImage'), APPIMAGE_EXIT_AFTER_INSTALL: 'true' });
  assert.ok(!fs.existsSync(home));
});

// The library goes to every distribution: what it asks for by name must be
// there on all of them (Debian's own SDL3 asks for libsndio, and did not start).
test('an SDL3 that needs more than the C library is not packaged', () => {
  const folder = temp();
  assert.throws(() => execFileSync('bash', [path.join(root, 'tools', 'appimage.sh'), path.join(folder, 'out')], { stdio: 'pipe',
    env: { PATH: process.env.PATH, XD2_APPDIR_ONLY: '1', XD2_BINARY: process.execPath, NODE_BIN: process.execPath,
      SDL3_LIB: process.execPath } }), /needs.*libstdc\+\+/s);
});
