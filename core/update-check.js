// Xenia Dashboard - Which games have a title update XboxUnity lists and Xenia
// does not hold: looked at one game at a time beside everything else, each at
// most once a day.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs/promises');
const path = require('node:path');

const DAY = 24 * 3600 * 1000;

// say(ids): the games with one pending, as it becomes known. find(game) asks
// (core/title-updates.js); installed(titleId) is what Xenia holds.
function createUpdateCheck({ data, games, find, installed, say, now = Date.now }) {
  const file = path.join(data, 'updates.json');
  let mode = 'run', busy = null, again = false;

  async function known() {
    try { return JSON.parse(await fs.readFile(file, 'utf8')); } catch { return {}; }
  }
  async function pending(one, entry) {
    if (!entry?.name) return false;
    const held = await installed(one.title_id);
    return !held.some(item => item.kind === 'update' && item.name === entry.name);
  }

  async function pass() {
    if (mode === 'off') return say([]);
    const cache = await known(), ids = [];
    let told = null;
    const tell = () => {
      if (told !== ids.join()) { told = ids.join(); say([...ids]); }
    };
    const list = games().filter(one => /^[0-9A-F]{8}$/.test(one.title_id || '') && one.rom_path);
    // What is already known first: the marks come back at once.
    for (const one of list) {
      if (cache[one.id]?.path === one.rom_path && await pending(one, cache[one.id])) ids.push(one.id);
    }
    tell();
    for (const one of list) {
      if (mode !== 'run') return;
      const entry = cache[one.id];
      if (entry?.path === one.rom_path && now() - entry.checked < DAY) continue;
      let found;
      try { found = await find({ title_id: one.title_id, path: one.rom_path }); }
      catch { continue; } // No answer: asked again next time.
      cache[one.id] = { path: one.rom_path, checked: now(), name: found?.name || null };
      await fs.mkdir(data, { recursive: true });
      await fs.writeFile(file, JSON.stringify(cache));
      const at = ids.indexOf(one.id);
      if (await pending(one, cache[one.id])) { if (at < 0) ids.push(one.id); }
      else if (at >= 0) ids.splice(at, 1);
      tell();
    }
  }

  // 'run', 'pause' (a game is being played) or 'off'. One pass at a time.
  function run(wanted) {
    mode = wanted || mode;
    if (mode === 'pause') return busy || Promise.resolve();
    if (busy) { again = true; return busy; }
    busy = (async () => {
      do { again = false; try { await pass(); } catch { /* Looked at again later. */ } } while (again);
    })().finally(() => { busy = null; });
    return busy;
  }

  return { run };
}

module.exports = { createUpdateCheck };
