// Xenia Dashboard - Tests for the achievements read from a disc's executable
// (core/disc-achievements.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { createCore } = require('./server');
const disc = require('./disc-achievements');

const TITLE = 0x4D5307D5;
const u16 = value => { const b = Buffer.alloc(2); b.writeUInt16BE(value); return b; };
const u32 = value => { const b = Buffer.alloc(4); b.writeUInt32BE(value); return b; };

// A title's own database: two achievements, in English and in Portuguese.
function spa() {
  const strings = texts => Buffer.concat([Buffer.from('XSTR'), u32(1), u32(0), u16(texts.length),
    ...texts.flatMap(([id, text]) => [u16(id), u16(Buffer.byteLength(text)), Buffer.from(text)])]);
  const one = (id, label, done, locked, score) => Buffer.concat([u16(id), u16(label), u16(done), u16(locked), u32(0), u16(score), Buffer.alloc(22)]);
  const entries = [
    [1, 0x58414348, Buffer.concat([Buffer.from('XACH'), u32(1), u32(0), u16(2), one(1, 1, 2, 3, 10), one(2, 4, 5, 6, 25)])],
    [1, 0x58535443, Buffer.concat([Buffer.from('XSTC'), u32(1), u32(0), u32(1)])],
    [3, 1, strings([[1, 'First Step'], [2, 'You began'], [3, 'Begin'], [4, 'Far Shore'], [5, 'You got there'], [6, 'Get there']])],
    [3, 9, strings([[1, 'Primeiro Passo'], [3, 'Comece'], [4, 'Outra Margem'], [6, 'Chegue lá']])]];
  const header = Buffer.concat([Buffer.from('XDBF'), u32(0x10000), u32(entries.length), u32(entries.length), u32(0), u32(0)]);
  let at = 0;
  const table = entries.map(([space, id, data]) => {
    const row = Buffer.concat([u16(space), u32(0), u32(id), u32(at), u32(data.length)]);
    at += data.length;
    return row;
  });
  return Buffer.concat([header, ...table, ...entries.map(entry => entry[2])]);
}

// An executable as the console loads it, holding the database as a resource.
const LOAD = 0x82000000, AT = 0x400;
function image() {
  const data = spa(), bytes = Buffer.alloc(AT + data.length);
  bytes.write('MZ');
  data.copy(bytes, AT);
  return bytes;
}

// LZX as a XEX stores it: one uncompressed block, cut in a chunk of a block.
function lzx(plain) {
  const head = Buffer.alloc(4);
  const bits = ((3 << 28) | (plain.length << 4)) >>> 0;
  head.writeUInt16LE(bits >>> 16, 0);
  head.writeUInt16LE(bits & 0xFFFF, 2);
  const stream = Buffer.concat([head, Buffer.alloc(12), plain]);
  const chunks = [];
  for (let at = 0; at < stream.length; at += 0x8000) {
    const piece = stream.subarray(at, at + 0x8000);
    chunks.push(u16(piece.length), piece);
  }
  return Buffer.concat([u32(0), Buffer.alloc(20), ...chunks, u16(0)]);
}

function xex({ compression = 0, encrypted = false } = {}) {
  const plain = image();
  let data = plain;
  if (compression === 1) data = plain.subarray(0, plain.length - 16);
  if (compression === 2) data = lzx(plain);
  const format = compression === 2 ? Buffer.concat([u32(36), u16(encrypted ? 1 : 0), u16(2), u32(0x8000), u32(data.length), Buffer.alloc(20)])
    : compression === 1 ? Buffer.concat([u32(16), u16(encrypted ? 1 : 0), u16(1), u32(data.length), u32(16)])
      : Buffer.concat([u32(8), u16(encrypted ? 1 : 0), u16(0)]);
  const header = Buffer.alloc(0x1000);
  header.write('XEX2');
  header.writeUInt32BE(header.length, 8);
  header.writeUInt32BE(0x400, 0x10);
  header.writeUInt32BE(3, 0x14);
  header.writeUInt32BE(0x000002FF, 0x28);
  header.writeUInt32BE(0x300, 0x2C);
  header.writeUInt32BE(20, 0x300);
  header.write('4D5307D5', 0x304, 'latin1');
  header.writeUInt32BE(LOAD + AT, 0x30C);
  header.writeUInt32BE(spa().length, 0x310);
  header.writeUInt32BE(LOAD, 0x400 + 0x110);
  header.writeUInt32BE(0x00040006, 0x18);
  header.writeUInt32BE(0x100, 0x1C);
  header.writeUInt32BE(0x000003FF, 0x20);
  header.writeUInt32BE(0x200, 0x24);
  header.writeUInt32BE(TITLE, 0x10C);
  format.copy(header, 0x200);
  header.writeUInt32BE(plain.length, 0x404);
  if (encrypted) {
    const retail = Buffer.from('20B185A59D28FDC340583FBB0896BF91', 'hex'), session = Buffer.alloc(16, 5);
    const wrap = crypto.createCipheriv('aes-128-ecb', retail, null).setAutoPadding(false);
    wrap.update(session).copy(header, 0x400 + 0x150);
    const whole = Buffer.concat([data, Buffer.alloc((16 - (data.length % 16)) % 16)]);
    data = crypto.createCipheriv('aes-128-cbc', session, Buffer.alloc(16)).setAutoPadding(false).update(whole);
  }
  return Buffer.concat([header, data]);
}

function game(options) {
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-disc-')), 'default.xex');
  fs.writeFileSync(file, xex(options));
  return file;
}
const FIRST = { id: 1, name: 'First Step', description: 'Begin', image: 0, gamerscore: 10 };
const SECOND = { id: 2, name: 'Far Shore', description: 'Get there', image: 0, gamerscore: 25 };

for (const compression of [0, 1, 2]) for (const encrypted of [false, true]) {
  test(`achievements are read from an executable (compression ${compression}${encrypted ? ', encrypted' : ''})`, async () => {
    assert.deepEqual(await disc.read(game({ compression, encrypted }), '4D5307D5'), [FIRST, SECOND]);
  });
}

// A read-only package (XBLA): blocks of 4 KiB, a hash table before every 170.
function xblaPackage(content, scattered) {
  const count = Math.ceil(content.length / 0x1000), header = 0xA000;
  const where = block => header + (block + Math.floor((block + 170) / 170) + (block < 170 ? 0 : 1)) * 0x1000;
  const bytes = Buffer.alloc(where(count + 1) + 0x1000);
  bytes.write('LIVE');
  bytes.writeUInt32BE(0x971A, 0x340);
  bytes[0x379] = 0x24;
  bytes[0x37B] = 1;
  bytes.writeUInt16LE(1, 0x37C);
  // The file's blocks, in order or backwards, chained in the hash tables.
  const blocks = Array.from({ length: count }, (_, i) => (scattered ? count - i : i + 1));
  blocks.forEach((block, i) => {
    content.copy(bytes, where(block), i * 0x1000, (i + 1) * 0x1000);
    const table = header + (block < 170 ? 0 : Math.floor(block / 170) * 171 + 1) * 0x1000;
    bytes.writeUIntBE(blocks[i + 1] ?? 0xFFFFFF, table + (block % 170) * 0x18 + 0x15, 3);
  });
  const entry = bytes.subarray(where(0), where(0) + 0x40);
  entry.write('default.xex');
  entry[0x28] = 11 | (scattered ? 0 : 0x40);
  entry.writeUIntLE(count, 0x29, 3);
  entry.writeUIntLE(blocks[0], 0x2F, 3);
  entry.writeInt16BE(-1, 0x32);
  entry.writeUInt32BE(content.length, 0x34);
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-xbla-')), 'Made Up');
  fs.writeFileSync(file, bytes);
  return file;
}

for (const scattered of [false, true]) {
  test(`an arcade package's own executable is read (${scattered ? 'scattered' : 'contiguous'} blocks)`, async () => {
    const whole = Buffer.concat([xex({ compression: 2, encrypted: true }), Buffer.alloc(200 * 0x1000)]);
    assert.deepEqual(await disc.read(xblaPackage(whole, scattered), '4D5307D5'), [FIRST, SECOND]);
  });
}

test('an arcade title may unpack to far more than it weighs', async () => {
  const bytes = xex({ compression: 1 });
  bytes.writeUInt32BE(90 * 1024 * 1024, 0x404);
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-big-')), 'default.xex');
  fs.writeFileSync(file, bytes);
  assert.deepEqual(await disc.read(file, '4D5307D5'), [FIRST, SECOND]);
});

test("Xenia's language is used where the game has it", async () => {
  const list = await disc.read(game(), '4D5307D5', 9);
  assert.deepEqual(list.map(one => [one.name, one.description]), [['Primeiro Passo', 'Comece'], ['Outra Margem', 'Chegue lá']]);
  assert.equal((await disc.read(game(), '4D5307D5', 7))[0].name, 'First Step');
});

test('another title, a cut file or no file gives nothing', async () => {
  assert.deepEqual(await disc.read(game(), '11112222'), []);
  const cut = game();
  fs.truncateSync(cut, 0x1100);
  assert.deepEqual(await disc.read(cut, '4D5307D5'), []);
  assert.deepEqual(await disc.read('/nowhere/at/all', '4D5307D5'), []);
});

test('before anyone has played, the page lists what the disc has', async () => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-before-'));
  fs.writeFileSync(path.join(root, 'portable.txt'), '');
  fs.writeFileSync(path.join(root, 'xenia_edge_linux.AppImage'), '');
  fs.copyFileSync(path.join(__dirname, 'fixtures', 'xenia-edge.config.toml'), path.join(root, 'xenia-edge.config.toml'));
  const library = path.join(root, 'games.json');
  fs.writeFileSync(library, JSON.stringify({ xenia_executable: path.join(root, 'xenia_edge_linux.AppImage'),
    games: [{ id: 'abc', title_id: '4D5307D5', title: 'Made Up', rom_path: game() }] }));
  const core = createCore({ library, home: root, platform: 'linux', data: path.join(root, 'data') });
  const answer = await core.handle({ cmd: 'achievements', game: '4D5307D5' });
  assert.deepEqual(answer.view.categories[0].rows.map(row => [row.label, row.description, row.choices[0]]), [
    ['On this disc', '', '0/2 · 0/35 G'],
    ['First Step', '10 G · Begin', 'Locked'],
    ['Far Shore', '25 G · Get there', 'Locked']]);
});
