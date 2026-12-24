// Xenia Dashboard - The achievements a game's own disc lists, before anyone
// has played it: its executable is decrypted and unpacked, and the title's
// database in it (XDBF) read. Ported from Xenia Manager 5.0.1 (XexFile.cs,
// SpaFile.cs).
// Copyright (c) 2025, shazzaam7 (BSD-3-Clause, see core/LICENSE.xenia-manager)
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const crypto = require('node:crypto');
const lzx = require('./lzx');
const xboxTitle = require('./xbox-title');

// An arcade executable of 1 MB can unpack to 90: room for that, and no more.
const MOST = 256 * 1024 * 1024;
// The keys every Xbox 360 wraps an executable's own key with: retail, devkit.
const KEYS = [Buffer.from('20B185A59D28FDC340583FBB0896BF91', 'hex'), Buffer.alloc(16)];

function unwrap(key, wrapped, data) {
  const session = crypto.createDecipheriv('aes-128-ecb', key, null).setAutoPadding(false).update(wrapped);
  return crypto.createDecipheriv('aes-128-cbc', session, Buffer.alloc(16)).setAutoPadding(false).update(data.subarray(0, data.length & ~15));
}

// LZX is stored in blocks, each naming the next one's size, cut in chunks.
function deblock(data, first) {
  const chunks = [];
  for (let start = 0, size = first; size > 0 && start + size <= data.length;) {
    const end = start + size, following = data.readUInt32BE(start);
    for (let at = start + 24; at + 2 <= end;) {
      const length = data.readUInt16BE(at);
      if (!length) break;
      chunks.push(data.subarray(at + 2, Math.min(end, at + 2 + length)));
      at += 2 + length;
    }
    start = end;
    size = following;
  }
  return Buffer.concat(chunks);
}

function unpack(data, format, imageSize) {
  const compression = format.readUInt16BE(6);
  if (compression === 0) return data;
  if (compression === 1) {
    const image = Buffer.alloc(imageSize);
    for (let row = 8, from = 0, to = 0; row + 8 <= format.length && to < imageSize; row += 8) {
      const length = format.readUInt32BE(row);
      data.copy(image, to, from, from + length);
      from += length;
      to += length + format.readUInt32BE(row + 4);
    }
    return image;
  }
  if (compression !== 2) throw Error('Unknown compression');
  return lzx.decompress(deblock(data, format.readUInt32BE(12)), imageSize, Math.log2(format.readUInt32BE(8)));
}

// The optional header of a kind, or null.
function optional(xex, wanted) {
  const count = Math.min(xex.readUInt32BE(0x14), 64);
  for (let i = 0; i < count; i++) if (xex.readUInt32BE(0x18 + i * 8) === wanted) return xex.readUInt32BE(0x1C + i * 8);
  return null;
}

// The resource of the unpacked executable named after the title, as its
// header lists them by the address the console loads it at.
function resource(xex, image, name) {
  const at = optional(xex, 0x000002FF);
  if (at === null || image.toString('latin1', 0, 2) !== 'MZ') return null;
  const load = xex.readUInt32BE(xex.readUInt32BE(0x10) + 0x110);
  for (let row = at + 4; row + 16 <= at + xex.readUInt32BE(at); row += 16) {
    if (xex.toString('latin1', row, row + 8).replace(/\0+$/, '').toUpperCase() !== name) continue;
    const from = xex.readUInt32BE(row + 8) - load;
    if (from >= 0 && image.toString('latin1', from, from + 4) === 'XDBF') return image.subarray(from, from + xex.readUInt32BE(row + 12));
  }
  return null;
}

function databaseOf(xex, titleId) {
  const info = optional(xex, 0x00040006), formatAt = optional(xex, 0x000003FF);
  if (xex.toString('latin1', 0, 4) !== 'XEX2' || info === null || formatAt === null) return null;
  if (xex.readUInt32BE(info + 12).toString(16).toUpperCase().padStart(8, '0') !== titleId) return null;
  const format = xex.subarray(formatAt, formatAt + xex.readUInt32BE(formatAt));
  const security = xex.readUInt32BE(0x10), imageSize = xex.readUInt32BE(security + 4);
  if (!imageSize || imageSize > MOST) return null;
  const data = xex.subarray(xex.readUInt32BE(8));
  const tries = format.readUInt16BE(4) ? KEYS.map(key => () => unwrap(key, xex.subarray(security + 0x150, security + 0x160), data)) : [() => data];
  for (const plain of tries) {
    try {
      const found = resource(xex, unpack(plain(), format, imageSize), titleId);
      if (found) return found;
    } catch { /* The wrong key unpacks to nonsense. */ }
  }
  return null;
}

// The achievements in a title's database, in a language where it has it.
function achievementsIn(database, language) {
  const rows = database.readUInt32BE(8), count = database.readUInt32BE(12);
  const base = 0x18 + rows * 18 + database.readUInt32BE(16) * 8;
  const entries = new Map();
  for (let i = 0; i < Math.min(count, rows); i++) {
    const at = 0x18 + i * 18, from = base + database.readUInt32BE(at + 10);
    entries.set(`${database.readUInt16BE(at)}:${database.readUInt32BE(at + 6)}`, database.subarray(from, from + database.readUInt32BE(at + 14)));
  }
  const table = entries.get(`1:${0x58414348}`);
  if (!table) return [];
  const strings = id => {
    const list = entries.get(`3:${id}`), found = new Map();
    for (let i = 0, at = 14; list && i < list.readUInt16BE(12) && at + 4 <= list.length; i++) {
      const length = list.readUInt16BE(at + 2);
      found.set(list.readUInt16BE(at), list.toString('utf8', at + 4, at + 4 + length));
      at += 4 + length;
    }
    return found;
  };
  const usual = entries.get(`1:${0x58535443}`)?.readUInt32BE(12) || 1;
  const wanted = strings(language || usual), fallback = strings(usual);
  const said = id => wanted.get(id) || fallback.get(id) || '';
  const list = [];
  for (let i = 0; i < table.readUInt16BE(12); i++) {
    const at = 14 + i * 36;
    if (at + 36 > table.length) break;
    list.push({ id: table.readUInt16BE(at), name: said(table.readUInt16BE(at + 2)), description: said(table.readUInt16BE(at + 6)), image: table.readUInt32BE(at + 8), gamerscore: table.readUInt16BE(at + 12) });
  }
  return list;
}

// Empty for anything that cannot be read as that title's disc.
async function read(file, titleId, language) {
  try {
    const database = databaseOf(await xboxTitle.readExecutable(file), titleId);
    return database ? achievementsIn(database, language) : [];
  } catch { return []; }
}

// The pictures the disc's database keeps, by number.
async function images(file, titleId) {
  const found = new Map();
  try {
    const database = databaseOf(await xboxTitle.readExecutable(file), titleId);
    if (!database) return found;
    const rows = database.readUInt32BE(8), count = database.readUInt32BE(12);
    const base = 0x18 + rows * 18 + database.readUInt32BE(16) * 8;
    for (let i = 0; i < Math.min(count, rows); i++) {
      const at = 0x18 + i * 18, from = base + database.readUInt32BE(at + 10);
      if (database.readUInt16BE(at) === 2) found.set(database.readUInt32BE(at + 6), database.subarray(from, from + database.readUInt32BE(at + 14)));
    }
  } catch { /* No pictures from it. */ }
  return found;
}

module.exports = { read, images };
