// Xenia Dashboard - "Run with": the Proton or Wine that runs a PC game's .exe,
// a game at a time, kept in <data>/runners.json for the launcher
// (launch.js). "Automatic" keeps no choice.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const runners = require('./runners');

function createRunWith({ library, data, home, pathEnv = process.env.PATH || '' }) {
  const file = path.join(data || '.', 'runners.json');
  const read = (name, none) => { try { return fs.readFileSync(name, 'utf8'); } catch { return none; } };
  let offered = []; // what the rows' numbers mean

  // A game's file and name: from the library, or added in the window.
  function gameOf(id) {
    const entry = (JSON.parse(read(library, '{}')).games || []).find(one => one.kind === 'native' && one.id === id);
    const added = read(path.join(data || '.', 'pc-ids.txt'), '').split('\n').map(line => line.split('\t')).find(one => one[0] === id);
    const where = entry?.rom_path || added?.[1];
    if (!where || path.extname(where).toLowerCase() !== '.exe') throw Error('This game needs no runner');
    return { id, path: where, title: entry?.title || path.basename(where, path.extname(where)) };
  }
  const chosen = () => JSON.parse(read(file, '{}'));

  async function view(id) {
    const game = gameOf(id);
    offered = await runners.detect({ home, pathEnv });
    const now = chosen()[id] || '';
    const rows = [{ path: '', label: 'Automatic' }, ...offered].map((one, at) => ({ id: `run.${at}`, label: one.label,
      description: one.path ? one.path : 'Proton through umu, or what this game already used',
      choices: [one.path === now ? 'In use' : 'Use'], choice: 0 }));
    return { view: { title: game.title, game: id, kind: 'runner', categories: [{ name: 'Run with', description: '', rows }] } };
  }

  function choose(id, at) {
    gameOf(id);
    const one = at === 0 ? { path: '' } : offered[at - 1];
    if (!one) throw Error('Unknown runner');
    const all = chosen();
    if (one.path) all[id] = one.path;
    else delete all[id];
    fs.mkdirSync(data, { recursive: true });
    fs.writeFileSync(`${file}.tmp`, JSON.stringify(all, null, 2));
    fs.renameSync(`${file}.tmp`, file);
    return view(id);
  }

  return { view, choose };
}

module.exports = { createRunWith };
