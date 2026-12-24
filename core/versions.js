// Xenia Dashboard - Getting, updating and choosing Xenia.
//
// The Xenia in use and where builds go come from the library until changed
// here; changes are written to <data>/xenia.json only. Builds stay where the 1.x
// app put them, so they and their saves carry over.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const releases = require('./xenia-releases');

function createVersions({ library, data, home, installs = process.env.XD2_XENIA_DIR, platform, request, download = releases.httpsFetcher, progress = () => {} }) {
  const file = data ? path.join(data, 'xenia.json') : '';
  const found = new Map(); // channel: the latest release seen
  const read = name => { try { return JSON.parse(fs.readFileSync(name, 'utf8')); } catch { return {}; } };
  const own = () => (file ? read(file) : {});
  function keep(change) {
    if (!file) throw Error('There is nowhere to keep this choice.');
    fs.mkdirSync(data, { recursive: true });
    fs.writeFileSync(`${file}.tmp`, JSON.stringify({ ...own(), ...change }, null, 2));
    fs.renameSync(`${file}.tmp`, file);
  }
  const executable = () => own().executable || read(library).xenia_executable || '';
  const root = () => own().installs || read(library).xenia_install_dir || installs || path.join(home, '.local', 'share', 'xenia-dashboard', 'xenia');
  const channels = () => Object.keys(releases.CHANNELS).filter(id => releases.supports(id, platform));
  const inUse = () => channels().find(id => releases.executablePath(root(), id, platform) === executable());
  const channel = () => (channels().includes(own().channel) ? own().channel : inUse() || channels()[0]);

  async function view() {
    const id = channel(), state = await releases.readState(root(), id), latest = found.get(id);
    const current = state.current && fs.existsSync(releases.executablePath(root(), id, platform)) ? state.current.tag : '';
    const fact = (rowId, label, value, description = '') => ({ id: rowId, label, description, choices: [value], choice: 0 });
    const press = (rowId, label, description) => ({ id: rowId, label, description });
    const rows = [
      { id: 'xenia:channel', label: 'Channel', description: 'Edge has the newest features; Canary is the long-standing community build', choices: channels().map(one => releases.CHANNELS[one].label), choice: channels().indexOf(id) },
      fact('xenia:installed', 'Installed version', current || 'Not installed'),
      fact('xenia:using', 'Games start with', inUse() ? releases.CHANNELS[inUse()].label : executable() ? 'Your own' : 'Nothing yet')
    ];
    if (latest) rows.push(fact('xenia:latest', 'Latest version', latest.tag, latest.notes));
    rows.push(press('check', 'Check for updates', 'Asks GitHub for the newest release'));
    if (!current) rows.push(press('install', 'Download and install', 'From the official releases, checked against their SHA-256'));
    else if (latest && latest.tag !== current) rows.push(press('install', 'Update Xenia', 'The version before is kept'));
    if (current && inUse() !== id) rows.push(press('use', 'Start games with this one', 'The other one stays installed'));
    if (current && state.previous) rows.push(fact('rollback', 'Go back to the version before', state.previous.tag, 'Press to install it again'));
    rows.push({ id: 'movexenia', label: 'Where Xenia is installed', description: 'Press to choose another folder; the builds installed move with it', text: root() });
    rows.push({ id: 'xenia:own', label: 'Use my own Xenia', description: 'The full path of its program file', text: executable() });
    rows.push({ id: 'xenia:auto', label: 'Update Xenia by itself', description: 'When the dashboard starts. Off: it only says there is a newer one', choices: ['Off', 'On'], choice: own().auto ? 1 : 0 });
    return { view: { title: '', game: '', kind: 'versions', categories: [{ name: 'Version and updates', description: '', rows }] } };
  }
  async function latestOf(id) {
    const release = await releases.latest(id, platform, request);
    found.set(id, release);
    return release;
  }
  async function install(id) {
    const release = found.get(id) || await latestOf(id);
    let shown = -1;
    await releases.downloadAndInstall(root(), id, platform, release, { fetcher: download, timeoutMs: 15 * 60 * 1000, onProgress: ({ received, total }) => {
      const percent = Math.floor(received * 100 / total);
      if (percent >= shown + 5 || percent === 100) { shown = percent; progress(`${percent}%`); }
    } });
    // The first Xenia is used at once; after that the player says which.
    if (!executable()) keep({ executable: releases.executablePath(root(), id, platform) });
    return release;
  }
  // The builds, with the saves a portable Xenia keeps beside them, move to a
  // "xenia" folder under the one chosen. One that already has builds is only
  // switched to.
  async function move({ text }) {
    if (!path.isAbsolute(text || '') || !fs.statSync(text, { throwIfNoEntry: false })?.isDirectory()) throw Error('There is no folder at that path.');
    const from = path.resolve(root());
    const to = path.resolve(path.basename(text) === 'xenia' ? text : path.join(text, 'xenia'));
    if (to === from) return view();
    const under = (inner, outer) => inner.startsWith(outer + path.sep);
    if (under(to, from) || under(from, to)) throw Error('Choose a folder outside the current Xenia folder.');
    const occupied = fs.existsSync(to) && fs.readdirSync(to).length > 0;
    let moved = false;
    if (!occupied && fs.existsSync(from)) {
      fs.mkdirSync(path.dirname(to), { recursive: true });
      try {
        fs.renameSync(from, to);
      } catch (error) {
        if (error.code !== 'EXDEV') throw error;
        // Another drive: the old ones go only once the copy is whole.
        try {
          await fs.promises.cp(from, to, { recursive: true, verbatimSymlinks: true, preserveTimestamps: true });
        } catch (failed) {
          fs.rmSync(to, { recursive: true, force: true });
          throw failed;
        }
        fs.rmSync(from, { recursive: true, force: true });
      }
      moved = true;
    }
    const used = executable();
    keep({ installs: to, ...(moved && under(used, from) ? { executable: path.join(to, path.relative(from, used)) } : {}) });
    return view();
  }
  async function set({ id, choice, text }) {
    if (id === 'xenia:channel') {
      if (!channels()[choice]) throw Error('Unknown choice');
      keep({ channel: channels()[choice] });
    } else if (id === 'xenia:auto') keep({ auto: choice === 1 });
    else if (id === 'xenia:own') {
      if (!path.isAbsolute(text || '') || !fs.statSync(text, { throwIfNoEntry: false })?.isFile()) throw Error('There is no file at that path.');
      keep({ executable: text });
    }
    return view(); // the rows that only tell something change nothing
  }
  // Only a Xenia this dashboard or the 1.x one installed is looked after.
  async function startup() {
    const id = inUse();
    if (!id) return {};
    const state = await releases.readState(root(), id);
    if (!state.current) return {};
    const release = await latestOf(id);
    if (release.tag === state.current.tag) return {};
    if (!own().auto) return { notice: { text: 'A new Xenia is available: {0}', args: [release.tag] } };
    await install(id);
    return { notice: { text: 'Xenia was updated to {0}', args: [release.tag] } };
  }
  const commands = {
    versions: view,
    movexenia: move,
    check: async () => { await latestOf(channel()); return view(); },
    install: async () => { await install(channel()); return view(); },
    use: async () => { keep({ executable: releases.executablePath(root(), channel(), platform) }); return view(); },
    rollback: async () => { await releases.rollback(root(), channel(), platform); return view(); },
    startup
  };
  return { executable, commands, set };
}

module.exports = { createVersions };
