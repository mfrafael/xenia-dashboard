// Xenia Dashboard - Tests of the settings' server (core/server.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { createCore } = require('./server');

// A made-up Xenia in a folder of its own: never the player's.
function setup({ optimized } = {}) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-core-'));
  const xenia = path.join(root, 'xenia');
  fs.mkdirSync(path.join(xenia, 'patches'), { recursive: true });
  fs.writeFileSync(path.join(xenia, 'portable.txt'), '');
  fs.writeFileSync(path.join(xenia, 'xenia_edge_linux.AppImage'), '');
  fs.copyFileSync(path.join(__dirname, 'fixtures', 'xenia-edge.config.toml'), path.join(xenia, 'xenia-edge.config.toml'));
  fs.writeFileSync(path.join(xenia, 'patches', '4D5307D5 - Made Up.patch.toml'),
    'title_id = "4D5307D5"\n\n[[patch]]\n    name = "60 FPS"\n    desc = "Faster"\n    is_enabled = false\n');
  const library = path.join(root, 'library.json');
  fs.writeFileSync(library, JSON.stringify({ xenia_executable: path.join(xenia, 'xenia_edge_linux.AppImage'),
    games: [{ id: 'abc', title_id: '4D5307D5', title: 'Made Up' }] }));
  return { xenia, core: createCore({ library, home: root, platform: 'linux', fetcher: async url => optimized && url.endsWith('.toml')
    ? new Response(optimized) : new Response('', { status: 404 }) }), file: path.join(xenia, 'xenia-edge.config.toml') };
}
const row = (view, id) => view.categories.flatMap(category => category.rows).find(one => one.id === id);

test('the system view offers choices and the one in use', async () => {
  const { core } = setup();
  const { view } = await core.handle({ cmd: 'open' });
  assert.equal(view.categories[0].name, 'Console');
  assert.deepEqual(row(view, 'Display.fullscreen').choices, ['On', 'Off']);
  assert.equal(row(view, 'Console.user_language').choices[row(view, 'Console.user_language').choice], 'English');
  assert.ok(view.categories.some(category => category.name.startsWith('Advanced: ')));
  const volume = row(view, 'APU.volume');
  assert.ok(volume.choices.includes('100') && volume.choices.includes('0'));
});

test('a choice is written to Xenia and read back, the original kept aside', async () => {
  const { core, file } = setup();
  const first = (await core.handle({ cmd: 'open' })).view;
  const off = row(first, 'Display.fullscreen').choices.indexOf('Off');
  const { view } = await core.handle({ cmd: 'set', id: 'Display.fullscreen', choice: off });
  assert.equal(row(view, 'Display.fullscreen').choice, off);
  assert.match(fs.readFileSync(file, 'utf8'), /^fullscreen = false/m);
  assert.ok(fs.existsSync(`${file}.nxe-backup`));
});

test('a game follows the system until a choice of its own, and can go back', async () => {
  const { core, xenia } = setup();
  const own = path.join(xenia, 'config', '4D5307D5.config.toml');
  let { view } = await core.handle({ cmd: 'open', game: '4D5307D5' });
  assert.equal(view.title, 'Made Up');
  const fullscreen = row(view, 'Display.fullscreen');
  assert.equal(fullscreen.choice, 0);
  assert.match(fullscreen.choices[0], /^System \((On|Off)\)$/);
  ({ view } = await core.handle({ cmd: 'set', game: '4D5307D5', id: 'Display.fullscreen', choice: fullscreen.choices.indexOf('Off') }));
  assert.match(fs.readFileSync(own, 'utf8'), /fullscreen = false/);
  ({ view } = await core.handle({ cmd: 'set', game: '4D5307D5', id: 'Display.fullscreen', choice: 0 }));
  assert.equal(fs.existsSync(own), false);
});

test('text is typed, and patches turn on and off', async () => {
  const { core, xenia, file } = setup();
  await core.handle({ cmd: 'open' });
  await core.handle({ cmd: 'set', id: 'Storage.content_root', text: '/tmp/content' });
  assert.match(fs.readFileSync(file, 'utf8'), /content_root = "\/tmp\/content"/);
  let { view } = await core.handle({ cmd: 'patches', game: '4D5307D5' });
  const patch = row(view, 'patch:60 FPS');
  assert.deepEqual([patch.choices, patch.choice], [['Off', 'On'], 0]);
  ({ view } = await core.handle({ cmd: 'patch', game: '4D5307D5', id: 'patch:60 FPS', choice: 1 }));
  assert.equal(row(view, 'patch:60 FPS').choice, 1);
  assert.match(fs.readFileSync(path.join(xenia, 'patches', '4D5307D5 - Made Up.patch.toml'), 'utf8'), /is_enabled = true/);
});

test('what cannot be done is said, not thrown', async () => {
  const { core, file } = setup();
  fs.rmSync(file);
  assert.match((await core.handle({ cmd: 'open' })).error, /Start any game once/);
  assert.match((await core.handle({ cmd: 'nonsense' })).error, /Unknown/);
});

test('the community\'s settings for a game are shown first, then applied', async () => {
  const { xenia, core } = setup({ optimized: '# Title Name: Made Up\n[Display]\nfullscreen = false\n[Nope]\nnothing = 1\n' });
  let { view } = await core.handle({ cmd: 'optimized', game: '4D5307D5' });
  assert.equal(view.kind, 'optimized');
  assert.deepEqual(row(view, 'change:Display.fullscreen').choices, ['On → Off']);
  assert.ok(row(view, 'apply'));
  assert.equal(fs.existsSync(path.join(xenia, 'config', '4D5307D5.config.toml')), false);
  ({ view } = await core.handle({ cmd: 'apply', game: '4D5307D5' }));
  assert.match(fs.readFileSync(path.join(xenia, 'config', '4D5307D5.config.toml'), 'utf8'), /fullscreen = false/);
  assert.equal(row(view, 'apply'), undefined);
  assert.equal(view.categories[0].rows[0].label, 'Already applied');
});

test('a game nobody tuned says so', async () => {
  const { core } = setup();
  const { view } = await core.handle({ cmd: 'optimized', game: '4D5307D5' });
  assert.equal(view.categories[0].rows[0].label, 'None for this game yet');
});
