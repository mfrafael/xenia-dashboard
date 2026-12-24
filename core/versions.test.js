// Xenia Dashboard - Tests of getting and updating Xenia (core/versions.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const crypto = require('node:crypto');
const { createCore } = require('./server');

const program = tag => Buffer.concat([Buffer.from([0x7f, 0x45, 0x4c, 0x46]), Buffer.from(tag)]);
// A made-up GitHub: one release a channel, changed by setting github.tag.
function setup({ library = {} } = {}) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-versions-'));
  const file = path.join(root, 'library.json'), data = path.join(root, 'data');
  fs.writeFileSync(file, JSON.stringify({ games: [], ...library }));
  const github = { tag: 'aaa1111', asked: 0 };
  const request = async url => {
    github.asked++;
    const edge = url.includes('xenia-edge'), repo = edge ? 'has207/xenia-edge' : 'xenia-canary/xenia-canary';
    // Edge puts the version in the file's name since December 2026.
    const name = edge ? `xenia_edge_${github.tag}_linux.AppImage` : 'xenia_canary_linux.AppImage', bytes = program(github.tag);
    return Buffer.from(JSON.stringify({ tag_name: github.tag, published_at: '2026-12-01', body: 'notes', assets: [{ name, size: bytes.length,
      browser_download_url: `https://github.com/${repo}/releases/download/${github.tag}/${name}`, digest: `sha256:${crypto.createHash('sha256').update(bytes).digest('hex')}` }] }));
  };
  const download = async () => ({ status: 200, ok: true, headers: { get: () => null }, body: [program(github.tag)] });
  const said = [];
  const make = () => createCore({ library: file, data, home: root, platform: 'linux', request, download, progress: one => said.push(one) });
  return { root, data, file, github, said, make, core: make() };
}
const rows = view => view.categories[0].rows;
const row = (view, id) => rows(view).find(one => one.id === id);
const value = (view, id) => row(view, id)?.choices[row(view, id).choice];
const edge = root => path.join(root, '.local', 'share', 'xenia-dashboard', 'xenia', 'edge', 'xenia_edge_linux.AppImage');

test('with no Xenia yet, one is downloaded and becomes the one in use', async () => {
  const { core, root, data, file, said } = setup();
  let { view } = await core.handle({ cmd: 'versions' });
  assert.equal(view.kind, 'versions');
  assert.deepEqual(row(view, 'xenia:channel').choices, ['Xenia Edge', 'Xenia Canary']);
  assert.equal(value(view, 'xenia:installed'), 'Not installed');
  const before = fs.readFileSync(file, 'utf8');
  ({ view } = await core.handle({ cmd: 'install' }));
  assert.equal(value(view, 'xenia:installed'), 'aaa1111');
  assert.equal(value(view, 'xenia:using'), 'Xenia Edge');
  assert.ok(fs.statSync(edge(root)).mode & 0o100);
  assert.equal(JSON.parse(fs.readFileSync(path.join(data, 'xenia.json'), 'utf8')).executable, edge(root));
  assert.equal(fs.readFileSync(file, 'utf8'), before); // the 1.x library is only read
  assert.ok(said.length > 0);
});

test('a newer release is offered, installed, and can be left again', async () => {
  const { core, github } = setup();
  await core.handle({ cmd: 'install' });
  github.tag = 'bbb2222';
  let { view } = await core.handle({ cmd: 'check' });
  assert.equal(value(view, 'xenia:latest'), 'bbb2222');
  assert.equal(row(view, 'install').label, 'Update Xenia');
  ({ view } = await core.handle({ cmd: 'install' }));
  assert.equal(value(view, 'xenia:installed'), 'bbb2222');
  assert.equal(row(view, 'install'), undefined);
  assert.equal(value(view, 'rollback'), 'aaa1111');
  ({ view } = await core.handle({ cmd: 'rollback' }));
  assert.equal(value(view, 'xenia:installed'), 'aaa1111');
});

test('the other channel is installed beside it and only used when asked for', async () => {
  const { core } = setup();
  await core.handle({ cmd: 'install' });
  let { view } = await core.handle({ cmd: 'set', id: 'xenia:channel', choice: 1 });
  assert.equal(value(view, 'xenia:installed'), 'Not installed');
  ({ view } = await core.handle({ cmd: 'install' }));
  assert.equal(value(view, 'xenia:using'), 'Xenia Edge');
  ({ view } = await core.handle({ cmd: 'use' }));
  assert.equal(value(view, 'xenia:using'), 'Xenia Canary');
});

test('the 1.x choice of Xenia and folder are followed until changed here', async () => {
  const own = path.join(os.tmpdir(), `xd2-own-${process.pid}.AppImage`);
  fs.writeFileSync(own, 'x');
  const { core } = setup({ library: { xenia_executable: '/nowhere/else/xenia' } });
  let { view } = await core.handle({ cmd: 'versions' });
  assert.equal(row(view, 'xenia:own').text, '/nowhere/else/xenia');
  assert.equal(value(view, 'xenia:using'), 'Your own');
  ({ view } = await core.handle({ cmd: 'set', id: 'xenia:own', text: own }));
  assert.equal(row(view, 'xenia:own').text, own);
  assert.match((await core.handle({ cmd: 'set', id: 'xenia:own', text: '/does/not/exist' })).error, /no file/);
  fs.rmSync(own);
});

test('at start it only says there is a newer one, unless told to update by itself', async () => {
  const { core, github, make } = setup();
  assert.deepEqual(await core.handle({ cmd: 'startup' }), {}); // nothing of ours installed: not even asked
  assert.equal(github.asked, 0);
  await core.handle({ cmd: 'install' });
  github.tag = 'bbb2222';
  assert.deepEqual(await make().handle({ cmd: 'startup' }), { notice: { text: 'A new Xenia is available: {0}', args: ['bbb2222'] } });
  await core.handle({ cmd: 'set', id: 'xenia:auto', choice: 1 });
  assert.deepEqual(await make().handle({ cmd: 'startup' }), { notice: { text: 'Xenia was updated to {0}', args: ['bbb2222'] } });
  assert.deepEqual(await make().handle({ cmd: 'startup' }), {});
});

const exe = async core => row((await core.handle({ cmd: 'versions' })).view, 'xenia:own').text;
// The folder chosen holds them in a "xenia" of its own, as the 1.x did.
test('the builds move to a chosen folder, and the games start from there', async () => {
  const { make, root } = setup();
  const core = make();
  await core.handle({ cmd: 'install' });
  const before = await exe(core);
  assert.ok(fs.existsSync(before));
  const chosen = path.join(root, 'elsewhere');
  fs.mkdirSync(chosen);
  const { view } = await core.handle({ cmd: 'movexenia', text: chosen });
  const after = await exe(make());
  assert.ok(after.startsWith(path.join(chosen, 'xenia') + path.sep), after);
  assert.ok(fs.existsSync(after));
  assert.ok(!fs.existsSync(before));
  const row = view.categories[0].rows.find(one => one.id === 'movexenia');
  assert.equal(row.text, path.join(chosen, 'xenia'));
});

test('a folder that already has builds is switched to, and nothing is moved', async () => {
  const { make, root } = setup();
  const core = make();
  await core.handle({ cmd: 'install' });
  const before = await exe(core);
  const other = path.join(root, 'other', 'xenia');
  fs.mkdirSync(other, { recursive: true });
  fs.writeFileSync(path.join(other, 'kept.txt'), 'x');
  await core.handle({ cmd: 'movexenia', text: other });
  assert.ok(fs.existsSync(before));
  assert.equal(await exe(make()), before);
});

test('a folder inside the one in use, or none at all, is refused', async () => {
  const { make, root } = setup();
  const core = make();
  await core.handle({ cmd: 'install' });
  const before = await exe(core);
  const inside = path.join(root, '.local', 'share', 'xenia-dashboard', 'xenia', 'sub');
  fs.mkdirSync(inside, { recursive: true });
  await assert.rejects(async () => { const said = await core.handle({ cmd: 'movexenia', text: inside }); if (said.error) throw Error(said.error); });
  await assert.rejects(async () => { const said = await core.handle({ cmd: 'movexenia', text: path.join(root, 'nothing') }); if (said.error) throw Error(said.error); });
  assert.ok(fs.existsSync(before));
});
