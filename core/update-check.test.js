// Xenia Dashboard - Tests for the check of games' title updates (core/update-check.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { createUpdateCheck } = require('./update-check');

const games = [{ id: 'a', title_id: '4D000001', rom_path: '/g/a.iso' }, { id: 'b', title_id: '4D000002', rom_path: '/g/b.iso' },
  { id: 'p', title: 'A PC game' }];

function setup({ offers = { a: 'TU3_4D000001' }, held = [], fails = false } = {}) {
  const said = [], asked = [];
  const data = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-updates-'));
  let time = 0;
  const check = createUpdateCheck({ data, say: ids => said.push(ids), now: () => time, games: () => games,
    installed: async () => held.map(name => ({ kind: 'update', name })),
    find: async game => {
      asked.push(game.title_id);
      if (fails) throw Error('offline');
      const id = games.find(one => one.title_id === game.title_id).id;
      return offers[id] ? { name: offers[id] } : null;
    } });
  return { check, said, asked, held, later: ms => { time += ms; } };
}

test('the games with an update not installed are told, PC games passed by', async () => {
  const { check, said, asked } = setup();
  await check.run('run');
  assert.deepEqual(said.at(-1), ['a']);
  assert.deepEqual(asked, ['4D000001', '4D000002']);
});

test('an installed one is not pending, and no one is asked twice in a day', async () => {
  const { check, said, asked, held, later } = setup();
  await check.run('run');
  held.push('TU3_4D000001');
  await check.run('run');
  assert.deepEqual(said.at(-1), []);
  assert.equal(asked.length, 2);
  later(25 * 3600 * 1000);
  await check.run('run');
  assert.equal(asked.length, 4);
});

test('off says none and asks no one; paused waits', async () => {
  const off = setup();
  await off.check.run('off');
  assert.deepEqual(off.said, [[]]);
  assert.equal(off.asked.length, 0);
  const paused = setup();
  await paused.check.run('pause');
  assert.equal(paused.asked.length, 0);
  await paused.check.run('run');
  assert.equal(paused.asked.length, 2);
});

test('without a network nothing is remembered', async () => {
  const { check, said, asked } = setup({ fails: true });
  await check.run('run');
  assert.deepEqual(said.at(-1), []);
  await check.run('run');
  assert.equal(asked.length, 4);
});

// The window knows a game by the id on its list (core/library.js), which is
// not the library's own: a mark under any other id is never seen.
test('the games are told by the ids the window lists them under', () => {
  const { shown } = require('./library');
  const library = { games: [
    { id: 'f00d', kind: 'xenia', title: 'Tin Orchard', title_id: '4D000001', rom_path: '/g/a.iso' },
    { id: 'beef', kind: 'native', title: 'A PC game', rom_path: '/g/p.exe' }] };
  assert.deepEqual(shown(library), [{ id: '4D000001', title_id: '4D000001', rom_path: '/g/a.iso' }]);
});
