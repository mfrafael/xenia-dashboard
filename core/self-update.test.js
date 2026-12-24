// Xenia Dashboard - Tests of the dashboard updating itself (core/self-update.js).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const crypto = require('node:crypto');
const { createSelfUpdate, newer } = require('./self-update');

// A made-up GitHub with one release, and the AppImage the dashboard runs from.
function setup({ tag = 'v2.1.0', current = '2.0.0', appimage = true, bytes = Buffer.from('new program'), digest } = {}) {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-update-'));
  const file = path.join(folder, 'Xenia-Dashboard.AppImage');
  fs.writeFileSync(file, 'old program', { mode: 0o755 });
  const sha = digest || crypto.createHash('sha256').update(bytes).digest('hex');
  const request = async () => Buffer.from(JSON.stringify({ tag_name: tag, assets: [{ name: 'Xenia-Dashboard.AppImage', size: bytes.length,
    browser_download_url: `https://github.com/mfrafael/xenia-dashboard/releases/download/${tag}/Xenia-Dashboard.AppImage`, digest: `sha256:${sha}` }] }));
  let downloads = 0;
  const download = async () => { downloads++; return { status: 200, ok: true, headers: { get: () => null }, body: [bytes] }; };
  const update = createSelfUpdate({ current, env: appimage ? { APPIMAGE: file } : {}, request, download });
  return { update, file, read: () => fs.readFileSync(file, 'utf8'), downloads: () => downloads };
}

test('a later version is one with greater numbers, or the release of a trial one', () => {
  assert.ok(newer('v2.0.1', '2.0.0'));
  assert.ok(newer('2.10.0', '2.9.0'));
  assert.ok(newer('2.0.0', '2.0.0-dev'));
  assert.ok(!newer('v1.6.0', '2.0.0-dev'));
  assert.ok(!newer('2.0.0', '2.0.0'));
  assert.ok(!newer('nonsense', '2.0.0'));
});

test('told only: the new version is named and nothing is downloaded', async () => {
  const { update, read, downloads } = setup();
  const said = await update.commands['app.update']({ mode: 'notify' });
  assert.deepEqual(said.notice, { text: 'A new version of the dashboard is available: {0}', args: ['2.1.0'] });
  assert.equal(downloads(), 0);
  assert.equal(read(), 'old program');
});

test('by itself: the AppImage is replaced, still a program', async () => {
  const { update, file, read } = setup();
  const said = await update.commands['app.update']({ mode: 'auto' });
  assert.deepEqual(said.notice, { text: 'The dashboard was updated to {0}; it starts next time', args: ['2.1.0'] });
  assert.equal(read(), 'new program');
  assert.ok(fs.statSync(file).mode & 0o111);
});

test('a file that is not what GitHub published leaves the old one', async () => {
  const { update, read } = setup({ digest: 'a'.repeat(64) });
  const said = await update.commands['app.install']();
  assert.equal(said.notice.text, 'The dashboard was not updated: {0}');
  assert.equal(read(), 'old program');
});

test('run from the source, it can only be told of a new version', async () => {
  const { update, downloads } = setup({ appimage: false });
  const said = await update.commands['app.install']();
  assert.equal(said.notice.text, 'A new version of the dashboard is available: {0}');
  assert.equal(downloads(), 0);
});

test('nothing newer: silent at the start, said when asked', async () => {
  const { update } = setup({ tag: 'v2.0.0' });
  assert.deepEqual(await update.commands['app.update']({ mode: 'auto' }), {});
  assert.equal((await update.commands['app.install']()).notice.text, 'The dashboard is up to date');
});

// The same release on Windows: the installer, and the folder the app runs from.
function windows({ installed = true, digest } = {}) {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'xd2-update-'));
  if (installed) fs.writeFileSync(path.join(folder, 'Uninstall.exe'), 'x');
  const bytes = Buffer.from('new installer'), name = 'Xenia-Dashboard-2.1.0-Setup.exe';
  const sha = digest || crypto.createHash('sha256').update(bytes).digest('hex');
  const request = async () => Buffer.from(JSON.stringify({ tag_name: 'v2.1.0', assets: [{ name, size: bytes.length,
    browser_download_url: `https://github.com/mfrafael/xenia-dashboard/releases/download/v2.1.0/${name}`, digest: `sha256:${sha}` }] }));
  const download = async () => ({ status: 200, ok: true, headers: { get: () => null }, body: [bytes] });
  const started = [];
  const update = createSelfUpdate({ current: '2.0.0', platform: 'win32', folder, env: {}, request, download,
    start: (file, args) => started.push([path.basename(file), fs.readFileSync(file, 'utf8'), args]) });
  return { update, started };
}

test('on Windows the new installer is checked and left to work once, silently', async () => {
  const { update, started } = windows();
  const said = await update.commands['app.update']({ mode: 'auto' });
  assert.equal(said.notice.text, 'The dashboard was updated to {0}; it starts next time');
  await update.commands['app.install']();
  assert.deepEqual(started, [['Xenia-Dashboard-2.1.0-Setup.exe', 'new installer', ['/S', '--updated']]]);
});

test('on Windows an installer that is not what GitHub published is not run', async () => {
  const { update, started } = windows({ digest: 'a'.repeat(64) });
  const said = await update.commands['app.install']();
  assert.equal(said.notice.text, 'The dashboard was not updated: {0}');
  assert.equal(started.length, 0);
});

test('the portable Windows .exe can only be told of a new version', async () => {
  const { update, started } = windows({ installed: false });
  const said = await update.commands['app.install']();
  assert.equal(said.notice.text, 'A new version of the dashboard is available: {0}');
  assert.equal(started.length, 0);
});
