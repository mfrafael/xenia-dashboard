// Xenia Dashboard - Tests for "Run with": what runs a PC game's .exe.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const { createCore } = require('./server');

function setup(t) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-run-'));
  t.after(() => fs.rmSync(root, { recursive: true, force: true }));
  const put = (file, text = '') => { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(file, text); fs.chmodSync(file, 0o755); return file; };
  const data = path.join(root, 'data');
  const proton = put(path.join(root, '.local', 'share', 'Steam', 'compatibilitytools.d', 'GE-Test', 'proton'));
  const wine = put(path.join(root, 'bin', 'wine'));
  const game = put(path.join(root, 'ports', 'Kart.exe'));
  put(path.join(data, 'games.json'), JSON.stringify({ runner: 'wine', games: [] }));
  put(path.join(data, 'games.tsv'), '');
  put(path.join(data, 'pc-games.txt'), `${game}\n`);
  put(path.join(data, 'pc-ids.txt'), `pc1\t${game}\n`);
  const core = createCore({ library: path.join(data, 'games.json'), data, home: root, platform: 'linux', pathEnv: path.join(root, 'bin') });
  const launch = () => JSON.parse(execFileSync(process.execPath, [path.join(__dirname, 'launch.js'), data, 'pc1', '--show'],
    { env: { ...process.env, HOME: root }, encoding: 'utf8' }));
  return { root, proton, wine, game, core, launch };
}
const rows = answer => answer.view.categories[0].rows.map(row => [row.id, row.label, row.choices[0]]);

test('Proton builds and Wine are offered, and the game is started with the one chosen', async t => {
  const { proton, wine, game, core, launch } = setup(t);
  const first = await core.handle({ cmd: 'runner', game: 'pc1' });
  assert.equal(first.view.kind, 'runner');
  assert.equal(first.view.title, 'Kart');
  assert.deepEqual(rows(first), [['run.0', 'Automatic', 'In use'], ['run.1', 'GE-Test', 'Use'], ['run.2', 'System Wine', 'Use']]);
  assert.equal(launch().command[0], 'umu-run');

  assert.deepEqual(rows(await core.handle({ cmd: 'run.1', game: 'pc1' })).map(row => row[2]), ['Use', 'In use', 'Use']);
  assert.deepEqual(launch().command, ['umu-run', game]);
  assert.equal(launch().env.PROTONPATH, path.dirname(proton));

  await core.handle({ cmd: 'run.2', game: 'pc1' });
  assert.deepEqual(launch().command, [wine, game]);

  await core.handle({ cmd: 'run.0', game: 'pc1' });
  assert.equal(launch().command[0], 'umu-run');
});

test('only a PC game that is an .exe has something to choose', async t => {
  const { core } = setup(t);
  assert.ok((await core.handle({ cmd: 'runner', game: 'nope' })).error);
  assert.ok((await core.handle({ cmd: 'run.9', game: 'pc1' })).error);
});
