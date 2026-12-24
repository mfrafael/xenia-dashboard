// Xenia Dashboard - A game's title update from XboxUnity, where Xenia Edge gets
// them too: the newest one made for this disc (its media ID and version). Only
// the game's title ID is sent. What comes back is installed only if it is that
// package: its type, title, disc and the hash XboxUnity lists for it.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs/promises');
const path = require('node:path');
const installer = require('./content-installer');
const xboxTitle = require('./xbox-title');

const BASE = 'https://xboxunity.net/Resources/Lib/';
const MOST = 64 * 1024 * 1024;
const WAIT = 15000;
const hex8 = value => value.toString(16).toUpperCase().padStart(8, '0');

function within(promise, ms) {
  let timer;
  const late = new Promise((_, fail) => { timer = setTimeout(() => fail(Error('XboxUnity took too long')), ms); });
  return Promise.race([promise, late]).finally(() => clearTimeout(timer));
}

// The newest update listed for the disc, or null.
function newest(listed, disc) {
  let best = null;
  for (const media of Array.isArray(listed?.MediaIDS) ? listed.MediaIDS : []) {
    if (![disc.media_id, '00000000'].includes(String(media?.MediaID).toUpperCase())) continue;
    for (const one of Array.isArray(media.Updates) ? media.Updates : []) {
      const found = { id: String(one.TitleUpdateID), number: Number(one.Version), size: Number(one.Size) * 1024, hash: String(one.hash).toUpperCase() };
      if (String(one.BaseVersion).toUpperCase() !== hex8(disc.version)) continue;
      if (!/^\d{1,10}$/.test(found.id) || !Number.isSafeInteger(found.number) || !/^[0-9A-F]{40}$/.test(found.hash) || !(found.size > 0 && found.size <= MOST)) continue;
      if (!best || found.number > best.number) best = found;
    }
  }
  return best;
}

function createTitleUpdates({ request, data }) {
  let offered = null; // the last one found

  // game: {title_id, path}. null: none for this disc, or not a disc to read.
  async function find(game) {
    offered = null;
    if (!game.path) return null;
    let disc;
    try { disc = await xboxTitle.readTitleInfo(game.path); } catch { return null; }
    if (disc.title_id !== game.title_id) return null;
    const answer = await within(request(`${BASE}TitleUpdateInfo.php?titleid=${game.title_id}`, 1024 * 1024), WAIT);
    const found = newest(JSON.parse(answer.toString('utf8')), disc);
    offered = found && { ...found, title_id: game.title_id, media_id: disc.media_id, version: disc.version, name: `TU${found.number}_${game.title_id}` };
    return offered;
  }

  function check(bytes, wanted) {
    const right = bytes.length === wanted.size && ['LIVE', 'PIRS', 'CON '].includes(bytes.toString('latin1', 0, 4))
      && bytes.readUInt32BE(0x344) === xboxTitle.CONTENT_TYPES.TITLE_UPDATE && hex8(bytes.readUInt32BE(0x360)) === wanted.title_id
      && [wanted.media_id, '00000000'].includes(hex8(bytes.readUInt32BE(0x354))) && bytes.readUInt32BE(0x358) === wanted.version
      && bytes.subarray(0x32C, 0x340).toString('hex').toUpperCase() === wanted.hash;
    if (!right) throw Error('What XboxUnity sent is not that title update');
  }

  async function install(titleId, contentRoot) {
    const wanted = offered?.title_id === titleId ? offered : null;
    if (!wanted) throw Error('Open DLC and updates again.');
    const bytes = await within(request(`${BASE}TitleUpdate.php?tuid=${wanted.id}`, MOST), WAIT * 8);
    check(bytes, wanted);
    await fs.mkdir(data, { recursive: true });
    const folder = await fs.mkdtemp(path.join(data, 'tu-'));
    try {
      const file = path.join(folder, wanted.name);
      await fs.writeFile(file, bytes);
      await installer.install(file, contentRoot);
    } finally { await fs.rm(folder, { recursive: true, force: true }); }
  }

  return { find, install };
}

module.exports = { createTitleUpdates, newest };
