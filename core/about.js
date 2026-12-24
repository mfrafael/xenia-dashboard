// Xenia Dashboard - A game's page of achievements, read from each profile
// (core/profiles.js), and its page of facts: x360db's, kept once asked, and
// what Xenia holds of the game.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs/promises');
const path = require('node:path');
const profiles = require('./profiles');
const disc = require('./disc-achievements');

const INFO = 'https://raw.githubusercontent.com/xenia-manager/x360db/main/titles/';
// Xbox 360 content types, as folder names under content/<XUID>/<TITLEID>/.
const HELD = [['00000001', 'Saves'], ['00000002', 'DLC'], ['000B0000', 'Title updates']];
const PNG = Buffer.from('89504e470d0a1a0a', 'hex');
const LINE = 38; // what a row's label holds in every dashboard

const told = (id, label, value = '', description = '') => ({ id, label, description, choices: [value], choice: 0 });
const text = (value, limit) => (typeof value === 'string' ? value.replace(/\s+/g, ' ').trim().slice(0, limit) : '');

function lines(words) {
  const made = [];
  for (const word of words.split(' ').filter(Boolean)) {
    if (made.length && made[made.length - 1].length + 1 + word.length <= LINE) made[made.length - 1] += ` ${word}`;
    else made.push(word);
  }
  return made;
}

async function entries(directory) {
  try { return await fs.readdir(directory, { withFileTypes: true }); } catch { return []; }
}

function createAbout({ request, data }) {
  const page = (game, kind, name, rows) => ({ view: { title: game.title, game: game.id, kind, categories: [{ name, description: '', rows }] } });

  // Unpacking an executable takes a moment: done once a game and language.
  async function onDisc(game, file, language) {
    const cache = path.join(data, 'info', `${game.title_id}.disc2-${language || 0}.json`);
    try { return JSON.parse(await fs.readFile(cache, 'utf8')); } catch { /* Not read yet. */ }
    const list = file ? await disc.read(file, game.title_id, language) : [];
    if (list.length) {
      await fs.mkdir(path.dirname(cache), { recursive: true });
      await fs.writeFile(cache, JSON.stringify(list));
    }
    return list;
  }

  // Achievements' pictures, kept as files for the window to draw.
  const iconFile = (titleId, image) => path.join(data, 'info', 'icons', titleId, `${image >>> 0}.png`);
  async function keep(titleId, images) {
    for (const [image, bytes] of images) {
      if (!bytes.subarray(0, 8).equals(PNG)) continue;
      await fs.mkdir(path.dirname(iconFile(titleId, image)), { recursive: true });
      await fs.writeFile(iconFile(titleId, image), bytes);
    }
  }
  const held = async file => { try { await fs.access(file); return true; } catch { return false; } };
  // Each row gets its picture; those no profile holds come off the disc.
  async function illustrate(game, file, wanted) {
    const missing = async () => {
      for (const { one } of wanted) if (one.image && !await held(iconFile(game.title_id, one.image))) return true;
      return false;
    };
    if (file && await missing()) await keep(game.title_id, await disc.images(file, game.title_id));
    for (const { row, one, locked } of wanted) {
      if (!one.image || !await held(iconFile(game.title_id, one.image))) continue;
      row.icon = iconFile(game.title_id, one.image);
      row.faded = locked;
    }
  }

  // where: {game: {id, title, title_id}, path, content, language}
  async function achievements({ game, content, path: file, language }) {
    const rows = [], wanted = [];
    const add = (one, state, locked) => {
      rows.push(told(`about:achievement:${one.id}`, one.name, state, `${one.gamerscore} G · ${one.description}`));
      wanted.push({ row: rows[rows.length - 1], one, locked });
    };
    for (const profile of await profiles.list(content)) {
      let list = null;
      try { list = await profiles.achievements(content, profile.xuid, game.title_id); } catch { /* One Xenia could not read either. */ }
      if (!list?.length) continue;
      const done = list.filter(one => one.achieved);
      const score = some => some.reduce((sum, one) => sum + one.gamerscore, 0);
      rows.push(told(`about:player:${profile.xuid}`, profile.gamertag, `${done.length}/${list.length} · ${score(done)}/${score(list)} G`));
      await keep(game.title_id, await profiles.images(content, profile.xuid, game.title_id));
      for (const one of list) add(one, one.achieved ? 'Unlocked' : 'Locked', !one.achieved);
    }
    // Nobody has played it: what the disc itself lists.
    if (!rows.length) {
      const list = await onDisc(game, file, language), total = list.reduce((sum, one) => sum + one.gamerscore, 0);
      if (list.length) rows.push(told('about:disc', 'On this disc', `0/${list.length} · 0/${total} G`));
      for (const one of list) add(one, 'Locked', true);
    }
    if (!rows.length) rows.push(told('about:none', 'No achievements yet', '', 'Xenia keeps them once the game has been played with a profile'));
    await illustrate(game, file, wanted);
    return page(game, 'achievements', 'Achievements', rows);
  }

  async function facts(titleId) {
    const cache = path.join(data, 'info', `${titleId}.json`);
    try { return JSON.parse(await fs.readFile(cache, 'utf8')); } catch { /* Not asked yet. */ }
    const raw = JSON.parse((await request(`${INFO}${titleId}/info.json`, 1024 * 1024)).toString('utf8'));
    const found = { developer: text(raw?.developer, 120), publisher: text(raw?.publisher, 120),
      genre: Array.isArray(raw?.genre) ? raw.genre.map(one => text(one, 60)).filter(Boolean).slice(0, 6).join(', ') : '',
      release_date: text(raw?.release_date, 20), user_rating: text(raw?.user_rating, 10), description: text(raw?.description?.full, 4000) };
    await fs.mkdir(path.dirname(cache), { recursive: true });
    await fs.writeFile(cache, JSON.stringify(found));
    return found;
  }

  async function about({ game, content }) {
    let info = {}, why = '';
    try { info = await facts(game.title_id); } catch (error) { why = error.message; }
    const rows = why ? [told('about:why', 'Details unavailable', '', why)] : [];
    const add = (label, value) => { if (value) rows.push(told(`about:${label}`, label, value)); };
    add('Developer', info.developer);
    add('Publisher', info.publisher);
    add('Genre', info.genre);
    add('Release date', info.release_date);
    add('Rating', info.user_rating && `${info.user_rating} / 5`);
    add('Title ID', game.title_id);
    const counts = HELD.map(() => 0);
    for (const profile of await entries(content)) {
      if (!profile.isDirectory() || !/^[0-9A-F]{16}$/i.test(profile.name)) continue;
      for (const [at, [type]] of HELD.entries()) counts[at] += (await entries(path.join(content, profile.name, game.title_id, type))).length;
    }
    HELD.forEach(([, label], at) => add(label, String(counts[at])));
    for (const [at, line] of lines(info.description || '').entries()) rows.push(told(`about:text:${at}`, line));
    return page(game, 'about', 'About this game', rows);
  }

  return { achievements, about };
}

module.exports = { createAbout };
