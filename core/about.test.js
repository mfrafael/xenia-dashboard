// Xenia Dashboard - Tests for a game's achievements and facts (core/about.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const profiles = require('./profiles');
const { createCore } = require('./server');

// An Account and a .gpd as Xenia writes them, with made-up people and names.
const KEY = Buffer.from('E1BC159C73B1EAE9AB3170F3AD47EBF3', 'hex');
const hmac = data => crypto.createHmac('sha1', KEY).update(data).digest().subarray(0, 16);
function account(gamertag) {
  const info = Buffer.alloc(380);
  Buffer.from(gamertag, 'utf16le').swap16().copy(info, 8);
  const plain = Buffer.concat([Buffer.alloc(8, 7), info]), hash = hmac(plain);
  return Buffer.concat([hash, profiles.rc4(hmac(hash), plain)]);
}
function gpd(entries) {
  const datas = entries.map(({ id, gamerscore, achieved, texts, image = 0 }) => {
    const head = Buffer.alloc(0x1C);
    head.writeUInt32BE(0x1C, 0);
    head.writeUInt32BE(id, 4);
    head.writeUInt32BE(image, 8);
    head.writeUInt32BE(gamerscore, 12);
    head.writeUInt32BE(achieved ? 0x20000 : 0, 16);
    return Buffer.concat([head, Buffer.from(texts.join('\0') + '\0', 'utf16le').swap16()]);
  });
  const header = Buffer.alloc(0x18);
  header.write('XDBF', 0, 'latin1');
  header.writeUInt32BE(entries.length, 8);
  header.writeUInt32BE(entries.length, 12);
  const table = Buffer.alloc(entries.length * 18);
  let offset = 0;
  datas.forEach((data, at) => {
    table.writeUInt16BE(1, at * 18);
    table.writeUInt32BE(offset, at * 18 + 10);
    table.writeUInt32BE(data.length, at * 18 + 14);
    offset += data.length;
  });
  return Buffer.concat([header, table, ...datas]);
}

function setup(request) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-about-'));
  const xenia = path.join(root, 'xenia');
  fs.mkdirSync(xenia);
  fs.writeFileSync(path.join(xenia, 'portable.txt'), '');
  fs.writeFileSync(path.join(xenia, 'xenia_edge_linux.AppImage'), '');
  fs.copyFileSync(path.join(__dirname, 'fixtures', 'xenia-edge.config.toml'), path.join(xenia, 'xenia-edge.config.toml'));
  const library = path.join(root, 'games.json');
  fs.writeFileSync(library, JSON.stringify({ rom_directories: [], xenia_executable: path.join(xenia, 'xenia_edge_linux.AppImage'),
    games: [{ id: 'abc', title_id: '4D5307D5', title: 'Made Up' }] }));
  const core = createCore({ library, home: root, platform: 'linux', data: path.join(root, 'data'), request });
  return { content: path.join(xenia, 'content'), core };
}
const XUID = 'E000000000000001';
function player(content, gamertag, entries) {
  const folder = path.join(content, XUID, 'FFFE07D1', '00010000', XUID);
  fs.mkdirSync(folder, { recursive: true });
  fs.writeFileSync(path.join(folder, 'Account'), account(gamertag));
  if (entries) fs.writeFileSync(path.join(folder, '4D5307D5.gpd'), gpd(entries));
}
const rows = answer => answer.view.categories[0].rows;

test("a player's achievements are counted, the unlocked first", async () => {
  const { core, content } = setup();
  player(content, 'Quill', [
    { id: 1, gamerscore: 10, achieved: false, texts: ['Far Shore', 'You got there', 'Get there'] },
    { id: 2, gamerscore: 25, achieved: true, texts: ['First Step', 'You began', 'Begin'] }]);
  const answer = await core.handle({ cmd: 'achievements', game: '4D5307D5' });
  assert.equal(answer.view.kind, 'achievements');
  assert.equal(answer.view.title, 'Made Up');
  assert.deepEqual(rows(answer).map(row => [row.label, row.description, row.choices[0]]), [
    ['Quill', '', '1/2 · 25/35 G'],
    ['First Step', '25 G · You began', 'Unlocked'],
    ['Far Shore', '10 G · Get there', 'Locked']]);
});

// The pictures a .gpd keeps beside its achievements (XDBF namespace 2).
function withImages(entries, images) {
  const made = gpd(entries), count = entries.length;
  const old = made.subarray(0x18, 0x18 + count * 18), datas = made.subarray(0x18 + count * 18);
  const table = Buffer.alloc(images.length * 18);
  let offset = datas.length;
  images.forEach(([id, data], at) => {
    table.writeUInt16BE(2, at * 18);
    table.writeUInt32BE(id, at * 18 + 6);
    table.writeUInt32BE(offset, at * 18 + 10);
    table.writeUInt32BE(data.length, at * 18 + 14);
    offset += data.length;
  });
  const header = Buffer.from(made.subarray(0, 0x18));
  header.writeUInt32BE(count + images.length, 8);
  header.writeUInt32BE(count + images.length, 12);
  return Buffer.concat([header, old, table, datas, ...images.map(one => one[1])]);
}

test('each achievement comes with its picture, a locked one faded', async () => {
  const png = Buffer.from('89504e470d0a1a0a00', 'hex');
  const { core, content } = setup();
  const entries = [
    { id: 1, gamerscore: 10, achieved: false, image: 7, texts: ['Far Shore', 'You got there', 'Get there'] },
    { id: 2, gamerscore: 25, achieved: true, image: 8, texts: ['First Step', 'You began', 'Begin'] }];
  player(content, 'Quill', entries);
  fs.writeFileSync(path.join(content, XUID, 'FFFE07D1', '00010000', XUID, '4D5307D5.gpd'),
    withImages(entries, [[7, png], [8, png]]));
  const [who, first, second] = rows(await core.handle({ cmd: 'achievements', game: '4D5307D5' }));
  assert.equal(who.icon, undefined);
  assert.deepEqual(fs.readFileSync(first.icon), png);
  assert.equal(first.faded, false);
  assert.equal(second.faded, true);
  assert.notEqual(second.icon, first.icon);
});

test('a game not played yet says so', async () => {
  const { core, content } = setup();
  player(content, 'Quill');
  const answer = await core.handle({ cmd: 'achievements', game: '4D5307D5' });
  assert.deepEqual(rows(answer).map(row => [row.id, row.label]), [['about:none', 'No achievements yet']]);
});

test('the facts of a game, what Xenia holds of it and what it is about', async () => {
  const asked = [];
  const about = 'A made up island where the orchard keeper rows out every night to count the lanterns.';
  const { core, content } = setup(async url => {
    asked.push(url);
    return Buffer.from(JSON.stringify({ developer: 'Tin Works', publisher: 'Orchard House', genre: ['Puzzle', 'Sailing'],
      release_date: '2009-03-12', user_rating: '4.2', description: { full: about } }));
  });
  fs.mkdirSync(path.join(content, '0000000000000000', '4D5307D5', '00000002', 'pack'), { recursive: true });
  const answer = await core.handle({ cmd: 'about', game: '4D5307D5' });
  assert.equal(answer.view.kind, 'about');
  const facts = Object.fromEntries(rows(answer).filter(row => row.choices[0]).map(row => [row.label, row.choices[0]]));
  assert.deepEqual(facts, { Developer: 'Tin Works', Publisher: 'Orchard House', Genre: 'Puzzle, Sailing',
    'Release date': '2009-03-12', Rating: '4.2 / 5', 'Title ID': '4D5307D5', Saves: '0', DLC: '1', 'Title updates': '0' });
  const lines = rows(answer).filter(row => row.id.startsWith('about:text')).map(row => row.label);
  assert.ok(lines.length > 1 && lines.every(line => line.length <= 38));
  assert.equal(lines.join(' '), about);
  assert.match(asked[0], /x360db\/main\/titles\/4D5307D5\/info\.json$/);
  // Kept: asked once.
  await core.handle({ cmd: 'about', game: '4D5307D5' });
  assert.equal(asked.length, 1);
});

test('with no answer from x360db, what is here is still told', async () => {
  const { core } = setup(async () => { throw Error('offline'); });
  const answer = await core.handle({ cmd: 'about', game: '4D5307D5' });
  assert.equal(rows(answer)[0].label, 'Details unavailable');
  assert.ok(rows(answer).some(row => row.label === 'Title ID'));
});
