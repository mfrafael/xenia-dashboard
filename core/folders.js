// Xenia Dashboard - The page of the game folders: listed, added, taken off, and
// the games looked for again (core/library.js). Nothing on disk is removed.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { saveLibrary } = require('./scanner');
const { sync } = require('./library');

function createFolders({ library, data }) {
  let armed = ''; // the row pressed once, waiting for the second press
  const read = () => JSON.parse(fs.readFileSync(library, 'utf8'));
  const list = () => read().rom_directories || [];
  const save = folders => saveLibrary(library, { ...read(), rom_directories: folders, rom_directory: folders[0] || '' });

  function view(result) {
    const rows = list().map((folder, at) => ({ id: `unfolder.${at}`, label: folder,
      description: 'Press to take this folder off the list; its files stay',
      choices: [armed === `unfolder.${at}` ? 'Press again to remove' : 'Remove'], choice: 0 }));
    rows.push({ id: 'addfolder', label: 'Add a folder', description: 'A folder with your Xbox 360 games; the folders inside it are searched too' });
    rows.push({ id: 'rescan', label: 'Look for new games', description: 'Also done every time the dashboard starts' });
    if (result) {
      rows.push({ id: 'folders:found', label: 'Games found', description: '', choices: [String(result.games)], choice: 0 });
      for (const folder of result.failed) rows.push({ id: 'folders:failed', label: 'Could not read', description: folder, choices: [path.basename(folder)], choice: 0 });
    }
    return { ...(result ? { reload: true } : {}), view: { title: '', game: '', kind: 'folders', categories: [{ name: 'Game folders', description: '', rows }] } };
  }
  async function run({ cmd, text }) {
    const pressed = armed;
    armed = '';
    if (cmd === 'folders') return view();
    if (cmd === 'addfolder') {
      if (!path.isAbsolute(text || '') || !fs.statSync(text, { throwIfNoEntry: false })?.isDirectory()) throw Error('There is no folder at that path.');
      const have = list();
      if (!have.some(one => path.resolve(one) === path.resolve(text))) await save([...have, path.resolve(text)]);
    } else if (cmd !== 'rescan') {
      const at = Number(cmd.slice('unfolder.'.length)), have = list();
      if (!have[at]) return view();
      if (pressed !== cmd) { armed = cmd; return view(); }
      await save(have.filter((_, n) => n !== at));
    }
    return view(await sync({ data }));
  }
  return { handles: cmd => /^(folders|addfolder|rescan|unfolder\.\d+)$/.test(cmd), run };
}

module.exports = { createFolders };
