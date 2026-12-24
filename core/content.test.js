// Xenia Dashboard - Tests for DLC and title updates (core/content.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { createCore } = require('./server');

// A header as Xbox 360 packages have it, with made-up names.
function stfs(type, name, titleId = 0x4D5307D5) {
  const bytes = Buffer.alloc(0x4000);
  bytes.write('LIVE', 0, 'latin1');
  bytes.writeUInt32BE(type, 0x344);
  bytes.writeUInt32BE(titleId, 0x360);
  Buffer.from(name, 'utf16le').swap16().copy(bytes, 0x411);
  return bytes;
}

function setup() {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-content-'));
  const xenia = path.join(root, 'xenia'), roms = path.join(root, 'roms');
  fs.mkdirSync(xenia);
  fs.mkdirSync(roms);
  fs.writeFileSync(path.join(xenia, 'portable.txt'), '');
  fs.writeFileSync(path.join(xenia, 'xenia_edge_linux.AppImage'), '');
  fs.copyFileSync(path.join(__dirname, 'fixtures', 'xenia-edge.config.toml'), path.join(xenia, 'xenia-edge.config.toml'));
  const library = path.join(root, 'games.json');
  fs.writeFileSync(library, JSON.stringify({ rom_directories: [roms], xenia_executable: path.join(xenia, 'xenia_edge_linux.AppImage'),
    games: [{ id: 'abc', title_id: '4D5307D5', title: 'Made Up' }] }));
  const said = [];
  return { xenia, roms, said, core: createCore({ library, home: root, platform: 'linux', progress: far => said.push(far) }) };
}
const rows = answer => answer.view.categories[0].rows;

test('what is in the game folders for a game is offered, installed and then said to be', async () => {
  const { core, xenia, roms, said } = setup();
  fs.writeFileSync(path.join(roms, 'AAAA'), stfs(2, 'Map Pack'));
  fs.writeFileSync(path.join(roms, 'BBBB'), stfs(0xB0000, 'Update 2'));
  fs.writeFileSync(path.join(roms, 'CCCC'), stfs(2, 'Other Game', 0x11112222));

  let answer = await core.handle({ cmd: 'content', game: '4D5307D5' });
  assert.equal(answer.view.kind, 'content');
  assert.equal(answer.view.title, 'Made Up');
  assert.deepEqual(rows(answer).map(row => [row.id, row.label, row.choices[0]]),
    [['pkg.0', 'Map Pack', 'Install'], ['pkg.1', 'Update 2', 'Install']]);

  answer = await core.handle({ cmd: 'pkg.1', game: '4D5307D5' });
  const there = path.join(xenia, 'content', '0000000000000000', '4D5307D5', '000B0000', 'BBBB');
  assert.deepEqual(fs.readFileSync(there), fs.readFileSync(path.join(roms, 'BBBB')));
  assert.deepEqual(rows(answer).map(row => row.choices[0]), ['Install', 'Installed']);
  assert.equal(said.at(-1), '100%');
});

test('a game with nothing to install says where it was looked for', async () => {
  const { core } = setup();
  const answer = await core.handle({ cmd: 'content', game: '4D5307D5' });
  assert.deepEqual(rows(answer).map(row => row.id), ['content:none']);
  assert.ok((await core.handle({ cmd: 'pkg.7', game: '4D5307D5' })).error);
});

// A disc's executable and an update's package, made up: media 0x1234ABCD, version 1.
function xex() {
  const bytes = Buffer.alloc(0x200);
  bytes.write('XEX2', 0, 'latin1');
  bytes.writeUInt32BE(0x200, 8);
  bytes.writeUInt32BE(1, 0x14);
  bytes.writeUInt32BE(0x00040006, 0x18);
  bytes.writeUInt32BE(0x40, 0x1C);
  bytes.writeUInt32BE(0x1234ABCD, 0x40);
  bytes.writeUInt32BE(1, 0x44);
  bytes.writeUInt32BE(0x4D5307D5, 0x4C);
  return bytes;
}
const HASH = 'AB'.repeat(20);
function update({ title = 0x4D5307D5, media = 0x1234ABCD, hash = HASH } = {}) {
  const bytes = stfs(0xB0000, 'Made Up Update #2', title);
  bytes.writeUInt32BE(media, 0x354);
  bytes.writeUInt32BE(1, 0x358);
  Buffer.from(hash, 'hex').copy(bytes, 0x32C);
  return bytes;
}
// What xboxunity.net answers, cut to what is read.
const listed = (size = 0x4000) => JSON.stringify({ Type: 1, MediaIDS: [
  { MediaID: '99999999', Updates: [{ TitleUpdateID: '9', Version: '7', hash: HASH, Size: '16', BaseVersion: '00000001' }] },
  { MediaID: '1234ABCD', Updates: [
    { TitleUpdateID: '11', Version: '1', hash: 'CD'.repeat(20), Size: '16', BaseVersion: '00000001' },
    { TitleUpdateID: '12', Version: '2', hash: HASH, Size: String(size / 1024), BaseVersion: '00000001' },
    { TitleUpdateID: '13', Version: '3', hash: HASH, Size: '16', BaseVersion: '00000009' }] }] });

function online(answers) {
  const made = setup();
  const game = path.join(made.roms, 'default.xex');
  fs.writeFileSync(game, xex());
  const library = path.join(path.dirname(made.roms), 'games.json');
  const data = JSON.parse(fs.readFileSync(library, 'utf8'));
  data.games[0].rom_path = game;
  fs.writeFileSync(library, JSON.stringify(data));
  const asked = [];
  const core = createCore({ library, home: path.dirname(made.roms), platform: 'linux', data: path.join(path.dirname(made.roms), 'data'),
    request: async url => { asked.push(url); return answers(url); } });
  return { ...made, core, asked };
}

test('the newest title update for this disc is offered, downloaded and installed', async () => {
  const { core, asked, xenia } = online(url => Buffer.from(url.includes('TitleUpdateInfo') ? listed() : update()));
  let answer = await core.handle({ cmd: 'content', game: '4D5307D5' });
  assert.deepEqual(rows(answer).map(row => [row.id, row.label, row.description, row.choices[0]]),
    [['tu', 'Title update', 'TU 2 · 16 KB · XboxUnity', 'Download and install']]);
  assert.equal(asked[0], 'https://xboxunity.net/Resources/Lib/TitleUpdateInfo.php?titleid=4D5307D5');

  answer = await core.handle({ cmd: 'tu', game: '4D5307D5' });
  assert.ok(asked.includes('https://xboxunity.net/Resources/Lib/TitleUpdate.php?tuid=12'));
  const there = path.join(xenia, 'content', '0000000000000000', '4D5307D5', '000B0000', 'TU2_4D5307D5');
  assert.deepEqual(fs.readFileSync(there), update());
  assert.deepEqual(rows(answer).map(row => [row.id, row.choices[0]]), [['content:tu', 'Installed']]);
});

test('a download that is not that update is not installed', async () => {
  for (const bad of [update({ title: 0x11112222 }), update({ media: 0x99999999 }), update({ hash: 'EF'.repeat(20) }),
    update().subarray(0, 0x3000), Buffer.from('<html>busy</html>')]) {
    const { core, xenia } = online(url => Buffer.from(url.includes('TitleUpdateInfo') ? listed() : bad));
    await core.handle({ cmd: 'content', game: '4D5307D5' });
    assert.ok((await core.handle({ cmd: 'tu', game: '4D5307D5' })).error);
    assert.equal(fs.existsSync(path.join(xenia, 'content', '0000000000000000', '4D5307D5', '000B0000', 'TU2_4D5307D5')), false);
  }
});

test('with XboxUnity out of reach the page still opens and says so', async () => {
  const { core } = online(() => { throw Error('offline'); });
  const answer = await core.handle({ cmd: 'content', game: '4D5307D5' });
  assert.deepEqual(rows(answer).map(row => [row.id, row.label, row.choices[0], row.description]),
    [['content:tu', 'Title update', 'Not available', 'offline']]);
});

// Node gives an address 250 ms by default; XboxUnity's takes about that long.
test('a far server is given time to take the connection', () => {
  assert.ok(require('node:net').getDefaultAutoSelectFamilyAttemptTimeout() >= 5000);
});
