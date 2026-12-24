// Xenia Dashboard - A game's DLC and title updates: those found in the game
// folders, installed by copying the package where Xenia looks for it
// (core/content-installer.js).
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const path = require('node:path');
const installer = require('./content-installer');
const scanner = require('./scanner');
const { createTitleUpdates } = require('./title-updates');

const sized = bytes => (bytes >= 1 << 30 ? `${(bytes / (1 << 30)).toFixed(1)} GB` : `${Math.max(1, Math.round(bytes / (1 << 20)))} MB`);

function createContent({ progress = () => {}, request, data } = {}) {
  const online = createTitleUpdates({ request, data });
  let offered = { game: '', packages: [] }; // what the rows' numbers mean

  // where: {game: {id, title, title_id}, path, folders, content}
  async function view(where) {
    const { game, folders, content } = where;
    const found = (await scanner.scanPackagesIn(folders, undefined, () => {})).filter(one => one.title_id === game.title_id);
    offered = { game: game.title_id, packages: found };
    const have = await installer.listInstalled(content, game.title_id);
    const installed = new Set(have.map(one => `${one.kind}/${one.name}`));
    const taken = new Set();
    // XboxUnity's for this disc, first; the rest of the page does not wait on it.
    const top = [];
    try {
      const update = await online.find({ title_id: game.title_id, path: where.path });
      if (update) {
        const there = installed.has(`update/${update.name}`);
        if (there) taken.add(`update/${update.name}`);
        top.push({ id: there ? 'content:tu' : 'tu', label: 'Title update',
          description: `TU ${update.number} · ${update.size >= 1 << 20 ? sized(update.size) : `${Math.round(update.size / 1024)} KB`} · XboxUnity`,
          choices: [there ? 'Installed' : 'Download and install'], choice: 0 });
      }
    } catch (error) {
      top.push({ id: 'content:tu', label: 'Title update', description: error.message, choices: ['Not available'], choice: 0 });
    }
    const rows = found.map((one, at) => {
      const what = installer.kind(one.content_type), key = `${what.id}/${path.basename(one.path)}`;
      taken.add(key);
      return { id: `pkg.${at}`, label: one.display_name || one.name, description: `${what.label}, ${sized(one.size)}`,
        choices: [installed.has(key) ? 'Installed' : 'Install'], choice: 0 };
    });
    // Put there by other means: told, nothing to press.
    for (const one of have) if (!taken.has(`${one.kind}/${one.name}`)) {
      rows.push({ id: 'content:other', label: one.display_name || one.name, description: `${one.label}, ${sized(one.size)}`, choices: ['Installed'], choice: 0 });
    }
    rows.unshift(...top);
    if (!rows.length) rows.push({ id: 'content:none', label: 'Nothing found for this game', description: 'DLC and title updates are looked for in your game folders', choices: ['None'], choice: 0 });
    return { view: { title: game.title, game: game.id, kind: 'content', categories: [{ name: 'DLC and updates', description: '', rows }] } };
  }

  async function install(where, at) {
    const one = offered.game === where.game.title_id ? offered.packages[at] : null;
    if (!one) throw Error('That package was not found for this game. Open DLC and updates again.');
    let shown = -1;
    await installer.install(one.path, where.content, { onProgress: ({ received, total }) => {
      const percent = Math.floor(received * 100 / total);
      if (percent >= shown + 5 || percent === 100) { shown = percent; progress(`${percent}%`); }
    } });
    return view(where);
  }

  async function update(where) {
    progress('XboxUnity');
    // Asked from More, the page that offers it was never opened.
    await online.find({ title_id: where.game.title_id, path: where.path });
    await online.install(where.game.title_id, where.content);
    return view(where);
  }

  return { view, install, update };
}

module.exports = { createContent };
