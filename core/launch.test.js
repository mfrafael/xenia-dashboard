// Xenia Dashboard - Tests for what starts a game, on either system.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { plan } = require('./launch');

const library = { runner: 'wine', xenia_executable: 'C:/x/xenia_canary.exe', native_games: [] };
const windows = (file, kind) => plan({ data: 'C:/d', id: 'g1', file, kind, library, platform: 'win32', env: {} });

test('on Windows Xenia and games start as they are, with no Wine or Proton', () => {
  const console = windows('C:/roms/First.iso', 'xenia');
  assert.equal(console.command[0], 'C:/x/xenia_canary.exe');
  assert.equal(console.command.at(-1), 'C:\\roms\\First.iso'); // Windows' own separator
  assert.equal(console.command[1], '--fullscreen');
  assert.deepEqual(windows('C:/g/Kart.exe', 'native'), { cwd: 'C:\\g', command: ['C:\\g\\Kart.exe'], env: {}, native: true });
});

test('on Windows a batch file and a shortcut are started through cmd', () => {
  assert.deepEqual(windows('C:/My Games/Go.bat', 'native').command, ['cmd', '/d', '/c', 'C:\\My Games\\Go.bat']);
  assert.deepEqual(windows('C:/g/Go.lnk', 'native').command, ['cmd', '/d', '/c', 'start', '', '/wait', 'C:\\g\\Go.lnk']);
});

test('the .7z builds are opened with the 7-Zip beside the app', () => {
  const { sevenZipPath } = require('./xenia-releases');
  assert.equal(sevenZipPath(), require('node:path').join(__dirname, '..', '7za.exe'));
});

// An uncompressed ZIP with these files.
function zipOf(files) {
  const { crc32 } = require('./xenia-releases');
  const parts = [], index = [];
  let at = 0;
  for (const [name, text] of files) {
    const data = Buffer.from(text), head = Buffer.alloc(30), entry = Buffer.alloc(46);
    head.writeUInt32LE(0x04034b50, 0); head.writeUInt16LE(20, 4);
    entry.writeUInt32LE(0x02014b50, 0); entry.writeUInt16LE(20, 4); entry.writeUInt16LE(20, 6);
    for (const [to, shift] of [[head, 14], [entry, 16]]) {
      to.writeUInt32LE(crc32(data), shift); to.writeUInt32LE(data.length, shift + 4); to.writeUInt32LE(data.length, shift + 8);
      to.writeUInt16LE(name.length, shift + 12);
    }
    entry.writeUInt32LE(at, 42);
    parts.push(head, Buffer.from(name), data);
    index.push(entry, Buffer.from(name));
    at += head.length + name.length + data.length;
  }
  const end = Buffer.alloc(22), list = Buffer.concat(index);
  end.writeUInt32LE(0x06054b50, 0); end.writeUInt16LE(files.length, 8); end.writeUInt16LE(files.length, 10);
  end.writeUInt32LE(list.length, 12); end.writeUInt32LE(at, 16);
  return Buffer.concat([...parts, list, end]);
}

test('a Windows Edge whose program is xenia.exe is kept under the name the app uses', async t => {
  const fs = require('node:fs/promises'), path = require('node:path');
  const { install } = require('./xenia-releases');
  const root = await fs.mkdtemp(path.join(require('node:os').tmpdir(), 'xd2-edge-'));
  t.after(() => fs.rm(root, { recursive: true, force: true }));
  const archive = path.join(root, 'download.zip');
  const release = { tag: '20261224.2', asset: { name: 'xenia_edge_windows.zip', sha256: 'a'.repeat(64) } };
  for (const program of ['one', 'two']) { // and again over the one there
    await fs.writeFile(archive, zipOf([['xenia.exe', program], ['LICENSE', 'x']]));
    await install(root, 'edge', 'win32', release, archive);
    assert.equal(await fs.readFile(path.join(root, 'edge', 'xenia_edge.exe'), 'utf8'), program);
  }
});

test('the 1.x library is looked for where the 1.x kept it on each system', () => {
  const { oldFolder } = require('./library');
  const path = require('node:path');
  assert.equal(oldFolder({ platform: 'win32', env: { APPDATA: 'C:/u/AppData/Roaming' }, home: 'C:/u' }), path.win32.join('C:/u/AppData/Roaming', 'Xenia Dashboard'));
  assert.equal(oldFolder({ platform: 'linux', env: {}, home: '/h' }), '/h/.config/Xenia Dashboard');
  assert.equal(oldFolder({ platform: 'linux', env: { XDG_CONFIG_HOME: '/c' }, home: '/h' }), '/c/Xenia Dashboard');
});
