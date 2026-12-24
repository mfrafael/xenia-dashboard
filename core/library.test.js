// Xenia Dashboard - Tests for the library of its own (core/library.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const { sync } = require('./library');
const { execFileSync } = require('node:child_process');

async function world(t) {
  const root = await fs.mkdtemp(path.join(os.tmpdir(), 'xd2-lib-'));
  t.after(() => fs.rm(root, { recursive: true, force: true }));
  const dirs = { root, data: path.join(root, 'new'), old: path.join(root, 'old'), roms: path.join(root, 'roms') };
  await fs.mkdir(path.join(dirs.old, 'covers'), { recursive: true });
  await fs.mkdir(dirs.roms);
  return dirs;
}
const put = async (file, text = '') => { await fs.mkdir(path.dirname(file), { recursive: true }); await fs.writeFile(file, text); };
const read = async file => JSON.parse(await fs.readFile(file, 'utf8'));
const list = async data => (await fs.readFile(path.join(data, 'games.tsv'), 'utf8')).split('\n').filter(Boolean).map(line => line.split('\t'));

test('the first start brings the 1.x library over and leaves it as it was', async t => {
  const w = await world(t);
  const rom = path.join(w.roms, 'Star Quest.iso'), port = path.join(w.root, 'ports', 'Kart.AppImage');
  await put(rom); await put(port);
  const first = await sync({ data: path.join(w.root, 'probe'), old: path.join(w.root, 'none') });
  assert.equal(first.games, 0);
  const id = require('node:crypto').createHash('sha256').update(rom).digest('hex').slice(0, 20);
  await put(path.join(w.old, 'covers', `${id}.jpg`), 'picture');
  await put(path.join(w.old, 'library.json'), JSON.stringify({ rom_directories: [w.roms], rom_directory: w.roms,
    xenia_executable: '/opt/xenia/xenia_canary', runner: 'wine', games: [], game_names: { [id]: 'Star Quest: Deluxe' },
    native_games: [{ path: port, title: 'Kart' }] }));
  const before = await fs.readFile(path.join(w.old, 'library.json'), 'utf8');

  await sync({ data: w.data, old: w.old });

  assert.equal(await fs.readFile(path.join(w.old, 'library.json'), 'utf8'), before);
  const mine = await read(path.join(w.data, 'games.json'));
  assert.equal(mine.xenia_executable, '/opt/xenia/xenia_canary');
  const rows = await list(w.data);
  assert.deepEqual(rows.map(row => [row[1], row[3], row[4]]), [['Kart', port, 'native'], ['Star Quest: Deluxe', rom, 'xenia']]);
  assert.equal(rows[1][0], id);
  assert.equal(rows[1][2], path.join(w.data, 'covers', `${id}.jpg`));
  assert.equal(await fs.readFile(rows[1][2], 'utf8'), 'picture');
});

test('later starts read only its own library and find new games in its folders', async t => {
  const w = await world(t);
  await put(path.join(w.roms, 'First.iso'));
  await put(path.join(w.old, 'library.json'), JSON.stringify({ rom_directories: [w.roms], xenia_executable: '', games: [] }));
  await sync({ data: w.data, old: w.old });
  await fs.rm(w.old, { recursive: true });
  await put(path.join(w.roms, 'Second.iso'));

  const again = await sync({ data: w.data, old: w.old });

  assert.equal(again.games, 2);
  assert.deepEqual((await list(w.data)).map(row => row[1]), ['First', 'Second']);
});

test('discs are one game, a hidden game is left out, a missing folder is named', async t => {
  const w = await world(t);
  for (const name of ['Saga (Disc 1).iso', 'Saga (Disc 2).iso', 'Secret.iso']) await put(path.join(w.roms, name));
  const hidden = require('node:crypto').createHash('sha256').update(path.join(w.roms, 'Secret.iso')).digest('hex').slice(0, 20);
  const gone = path.join(w.root, 'unplugged');
  await put(path.join(w.data, 'games.json'), JSON.stringify({ rom_directories: [w.roms, gone], xenia_executable: '', games: [], hidden_game_ids: [hidden] }));

  const result = await sync({ data: w.data, old: w.old });

  assert.deepEqual((await list(w.data)).map(row => row[1]), ['Saga']);
  assert.deepEqual(result.failed, [gone]);
});

// The window keeps its own preferences in <data>/library.json.
test("the window's library.json is not taken for the games", async t => {
  const w = await world(t);
  await put(path.join(w.roms, 'First.iso'));
  await put(path.join(w.old, 'library.json'), JSON.stringify({ rom_directories: [w.roms], xenia_executable: '', games: [] }));
  await put(path.join(w.data, 'library.json'), '{"hidden_titles":[]}');

  const result = await sync({ data: w.data, old: w.old });

  assert.equal(result.games, 1);
  assert.equal(await fs.readFile(path.join(w.data, 'library.json'), 'utf8'), '{"hidden_titles":[]}');
});

test('the launcher starts an Xbox 360 game with the Xenia of its own library', async t => {
  const w = await world(t);
  const rom = path.join(w.roms, 'First.iso');
  await put(rom);
  await put(path.join(w.data, 'games.json'), JSON.stringify({ rom_directories: [w.roms], xenia_executable: '/opt/x/xenia_canary', runner: 'wine', games: [] }));
  await sync({ data: w.data, old: w.old });
  const [row] = await list(w.data);

  const { execFileSync } = require('node:child_process');
  const said = JSON.parse(execFileSync(process.execPath, [path.join(__dirname, 'launch.js'), w.data, row[0], '--show'],
    { env: { ...process.env, HOME: w.root }, encoding: 'utf8' }));

  const log = path.join(w.data, 'xenia-session.log');
  assert.deepEqual(said, { cwd: '/opt/x', env: {},
    command: ['/opt/x/xenia_canary', '--fullscreen', `--log_file=${log}`, '--log_level=2', rom] });
});

// Xenia Settings' page of the game folders (core/server.js).
test('folders are listed, added, taken off on the second press, and the games follow', async t => {
  const w = await world(t);
  const more = path.join(w.root, 'more');
  await put(path.join(w.roms, 'First.iso'));
  await put(path.join(more, 'Second.iso'));
  await put(path.join(w.data, 'games.json'), JSON.stringify({ rom_directories: [w.roms], xenia_executable: '', games: [] }));
  const { createCore } = require('./server');
  const core = createCore({ library: path.join(w.data, 'games.json'), data: w.data });
  const rows = answer => answer.view.categories[0].rows;
  const titles = async () => (await list(w.data)).map(row => row[1]);

  let answer = await core.handle({ cmd: 'folders' });
  assert.equal(answer.view.kind, 'folders');
  assert.deepEqual(rows(answer).map(row => row.id), ['unfolder.0', 'addfolder', 'rescan']);
  assert.equal(rows(answer)[0].label, w.roms);
  assert.equal(answer.reload, undefined);

  answer = await core.handle({ cmd: 'addfolder', text: more });
  assert.equal(answer.reload, true);
  assert.deepEqual(await titles(), ['First', 'Second']);
  assert.deepEqual(rows(answer).find(row => row.id === 'folders:found').choices, ['2']);
  assert.ok((await core.handle({ cmd: 'addfolder', text: 'not/absolute' })).error);

  answer = await core.handle({ cmd: 'unfolder.0' });
  assert.deepEqual(rows(answer)[0].choices, ['Press again to remove']);
  assert.deepEqual(await titles(), ['First', 'Second']);
  answer = await core.handle({ cmd: 'unfolder.0' });
  assert.equal(answer.reload, true);
  assert.deepEqual(await titles(), ['Second']);
  assert.equal(await fs.readFile(path.join(w.roms, 'First.iso'), 'utf8'), '');
});

// "Return to Arcade": Xenia goes back to its own list and stays open, so the
// launcher watches its log and closes it (as the 1.x app does).
test('the launcher closes Xenia when the game returns to the dashboard, and passes on a failure', async t => {
  const w = await world(t);
  const rom = path.join(w.roms, 'First.iso'), xenia = path.join(w.root, 'xenia', 'xenia_canary');
  await put(rom);
  await put(xenia, '#!/bin/sh\nfor a; do case $a in --log_file=*) log=${a#--log_file=};; esac; done\n[ -f "$0.fail" ] && exit 3\necho "i> KernelState::ExitToDashboard" >>"$log"\nexec sleep 30\n');
  await fs.chmod(xenia, 0o755);
  await put(path.join(w.data, 'games.json'), JSON.stringify({ rom_directories: [w.roms], xenia_executable: xenia, games: [] }));
  await sync({ data: w.data, old: w.old });
  const [row] = await list(w.data);
  const { spawnSync } = require('node:child_process');
  const launch = () => spawnSync(process.execPath, [path.join(__dirname, 'launch.js'), w.data, row[0]],
    { env: { ...process.env, HOME: w.root }, timeout: 20000 });

  const started = Date.now();
  assert.equal(launch().status, 0);
  assert.ok(Date.now() - started < 10000, 'Xenia was left open');

  await put(`${xenia}.fail`);
  assert.equal(launch().status, 3); // an old log line does not count, the code comes through
});

test('a game on several discs carries them all, and the one asked for starts', async () => {
  const data = await fs.mkdtemp(path.join(os.tmpdir(), 'xd2-discs-'));
  const roms = path.join(data, 'roms');
  await fs.mkdir(roms);
  const discs = [1, 2].map(n => path.join(roms, `Long Tale (Disc ${n}).iso`));
  for (const file of discs) await fs.writeFile(file, '');
  await fs.writeFile(path.join(data, 'games.json'), JSON.stringify({ xenia_executable: '/opt/xenia', rom_directories: [roms], games: [] }));
  await sync({ data, old: path.join(data, 'none') });
  const rows = (await fs.readFile(path.join(data, 'games.tsv'), 'utf8')).trim().split('\n').map(line => line.split('\t'));
  assert.equal(rows.length, 1);
  assert.equal(rows[0][3], discs[0]);
  assert.deepEqual(rows[0][5].split('\x1f'), discs);
  const launcher = path.join(__dirname, 'launch.js');
  const shown = (...more) => execFileSync(process.execPath, [launcher, data, rows[0][0], ...more, '--show'], { encoding: 'utf8' });
  assert.match(shown(), /Disc 1\)\.iso/);
  assert.match(shown(discs[1]), /Disc 2\)\.iso/);
  assert.match(shown('/etc/passwd'), /Disc 1\)\.iso/); // only the game's own discs
});
