// Xenia Dashboard - LZX decompression, as an Xbox 360 executable is packed.
// Ported from Xenia Manager 5.0.1 (LzxDecoder.cs, after libmspack's lzxd.c),
// without the x86 call translation these executables never use.
// Copyright (c) 2025, shazzaam7 (BSD-3-Clause, see core/LICENSE.xenia-manager)
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const FRAME = 32768, CHARS = 256;
const SLOTS = { 15: 30, 16: 32, 17: 34, 18: 36, 19: 38, 20: 42, 21: 50 };
const EXTRA = Array.from({ length: 51 }, (_, slot) => (slot < 4 ? 0 : Math.min(17, (slot >> 1) - 1)));
const BASE = EXTRA.reduce((all, extra) => (all.push(all[all.length - 1] + (1 << extra)), all), [0]);

// Bits come most significant first from 16-bit little-endian words.
function bitsOf(data) {
  const self = { buf: 0, left: 0, at: 0, data,
    ensure(n) {
      while (self.left < n) {
        const word = (data[self.at] || 0) | ((data[self.at + 1] || 0) << 8);
        self.at = Math.min(data.length, self.at + 2);
        self.buf = ((self.buf << 16) | word) >>> 0;
        self.left += 16;
      }
    },
    peek: n => (self.buf >>> (self.left - n)) & ((1 << n) - 1),
    drop(n) {
      self.left -= n;
      self.buf = self.left > 0 ? (self.buf & (0xFFFFFFFF >>> (32 - self.left))) >>> 0 : 0;
    },
    read(n) {
      if (!n) return 0;
      if (n > 16) return self.read(16) * (1 << (n - 16)) + self.read(n - 16);
      self.ensure(n);
      const value = self.peek(n);
      self.drop(n);
      return value;
    },
    reset() { self.buf = 0; self.left = 0; }
  };
  return self;
}

// A Huffman code from its lengths: a direct table, longer codes as a tree.
function tree(count, direct, maxLength) {
  return { count, direct, lengths: new Uint8Array(maxLength + 64), table: new Int32Array((1 << direct) + count * 4) };
}
function build({ count, direct, lengths, table }) {
  let pos = 0, mask = 1 << direct, bit = mask >> 1;
  let next = bit;
  table.fill(0);
  for (let length = 1; length <= direct; length++, bit >>= 1) {
    for (let symbol = 0; symbol < count; symbol++) {
      if (lengths[symbol] !== length) continue;
      if (pos + bit > mask) throw Error('Bad LZX code');
      table.fill(symbol, pos, pos + bit);
      pos += bit;
    }
  }
  if (pos === mask) return;
  pos *= 65536;
  mask *= 65536;
  bit = 1 << 15;
  for (let length = direct + 1; length < 17; length++, bit >>= 1) {
    for (let symbol = 0; symbol < count; symbol++) {
      if (lengths[symbol] !== length) continue;
      let leaf = Math.floor(pos / 65536);
      for (let i = 0; i < length - direct; i++) {
        if (!table[leaf]) table[leaf] = next++;
        leaf = table[leaf] << 1;
        if ((pos >>> (15 - i)) & 1) leaf++;
      }
      table[leaf] = symbol;
      pos += bit;
      if (pos > mask) throw Error('Bad LZX code');
    }
  }
}
function symbolOf({ count, direct, lengths, table }, bits) {
  bits.ensure(16);
  let found = table[bits.peek(direct)];
  for (let at = bits.left - direct - 1; found >= count; at--) {
    if (at < 0) throw Error('Bad LZX code');
    found = table[(found << 1) | ((bits.buf >>> at) & 1)];
  }
  bits.drop(lengths[found]);
  return found;
}

function decompress(data, size, windowBits) {
  const slots = SLOTS[windowBits];
  if (!slots) throw Error('Bad LZX window');
  const window = Buffer.alloc(1 << windowBits, 0xDC), wrap = window.length - 1;
  const pre = tree(20, 6, 20), main = tree(CHARS + slots * 8, 11, 800), lengths = tree(249, 10, 249), aligned = tree(8, 7, 8);
  const bits = bitsOf(data), output = Buffer.alloc(size);
  let at = 0, r0 = 1, r1 = 1, r2 = 1, type = 0, length = 0, remaining = 0;

  function readLengths(into, first, last) {
    for (let i = 0; i < 20; i++) pre.lengths[i] = bits.read(4);
    build(pre);
    for (let x = first; x < last;) {
      let code = symbolOf(pre, bits), run = 1, value = 0;
      if (code === 17) run = bits.read(4) + 4;
      else if (code === 18) run = bits.read(5) + 20;
      else {
        if (code === 19) { run = bits.read(1) + 4; code = symbolOf(pre, bits); }
        value = (into[x] + 17 - code) % 17;
      }
      while (run-- > 0) into[x++] = value;
    }
  }
  function header() {
    if (type === 3) {
      if (length & 1) bits.at++;
      bits.reset();
    }
    type = bits.read(3);
    length = remaining = bits.read(16) * 256 + bits.read(8);
    if (type === 2) {
      for (let i = 0; i < 8; i++) aligned.lengths[i] = bits.read(3);
      build(aligned);
    }
    if (type === 1 || type === 2) {
      readLengths(main.lengths, 0, CHARS);
      readLengths(main.lengths, CHARS, main.count);
      build(main);
      readLengths(lengths.lengths, 0, 249);
      build(lengths);
    } else if (type === 3) {
      bits.ensure(16);
      if (bits.left > 16) bits.at -= 2;
      bits.reset();
      if (bits.at + 12 > data.length) throw Error('LZX stream cut short');
      [r0, r1, r2] = [data.readUInt32LE(bits.at), data.readUInt32LE(bits.at + 4), data.readUInt32LE(bits.at + 8)];
      bits.at += 12;
    } else throw Error('Bad LZX block');
  }

  if (bits.read(1)) bits.read(32); // the x86 translation's size
  for (let frame = 0; frame < size; frame += FRAME) {
    const end = Math.min(size, frame + FRAME);
    while (at < end) {
      if (!remaining) {
        if (bits.at >= data.length && !bits.left) throw Error('LZX stream cut short');
        header();
      }
      const run = Math.min(remaining, end - at), stop = at + run;
      remaining -= run;
      if (type === 3) {
        if (bits.at + run > data.length) throw Error('LZX stream cut short');
        while (at < stop) window[at++ & wrap] = data[bits.at++];
        continue;
      }
      while (at < stop) {
        let element = symbolOf(main, bits);
        if (element < CHARS) { window[at++ & wrap] = element; continue; }
        element -= CHARS;
        let match = element & 7;
        if (match === 7) match += symbolOf(lengths, bits);
        match += 2;
        const slot = element >> 3;
        if (slot > 2) {
          const extra = EXTRA[slot];
          const offset = type === 2 && extra >= 3 ? bits.read(extra - 3) * 8 + symbolOf(aligned, bits) : bits.read(extra);
          [r0, r1, r2] = [BASE[slot] + offset - 2, r0, r1];
        } else if (slot === 1) [r0, r1] = [r1, r0];
        else if (slot === 2) [r0, r2] = [r2, r0];
        for (let i = 0; i < match; i++, at++) window[at & wrap] = window[(at - r0) & wrap];
      }
      remaining -= at - stop; // a match may run past the frame
    }
    // Each frame starts on a 16-bit boundary.
    if (bits.left > 0) bits.ensure(16);
    if (bits.left & 15) bits.drop(bits.left & 15);
    for (let i = frame; i < end; i++) output[i] = window[i & wrap];
  }
  return output;
}

module.exports = { decompress };
