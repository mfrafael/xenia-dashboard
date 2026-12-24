#!/usr/bin/env node
// Xenia Dashboard - Its own library: brought over from the 1.x app once, then
// kept from the game folders. Writes <data>/games.json (library.json there is the
// window's) and the list the window reads, <data>/games.tsv. The 1.x files are only read.
//
// usage: library.js <data folder> [<1.x settings folder>]
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const scanner = require('./scanner');
const nativeGames = require('./native-games');
const { groupGames } = require('./multidisc');

const exists = file => fs.access(file).then(() => true, () => false);
const readJson = async file => JSON.parse(await fs.readFile(file, 'utf8'));
const empty = () => ({ rom_directories: [], xenia_executable: '', runner: 'wine', runner_args: [], games: [], native_games: [] });

// The 1.x library and its covers, copied; an empty one when there is none.
async function importFrom(old, data) {
  const source = old && path.join(old, 'library.json');
  if (!source || !(await exists(source))) return empty();
  const library = await readJson(source);
  if (await exists(path.join(old, 'covers'))) await fs.cp(path.join(old, 'covers'), path.join(data, 'covers'), { recursive: true });
  return { ...library, rom_directories: scanner.romFolders(library) };
}

// A cover saved by hand or downloaded wins over the picture beside the game.
async function coverOf(game, data) {
  for (const extension of ['jpg', 'png']) {
    const file = path.join(data, 'covers', `${game.id}.${extension}`);
    if (await exists(file)) return file;
  }
  return game.cover_art_path;
}

async function nativeOf(entry) {
  const stem = entry.path.slice(0, entry.path.length - path.extname(entry.path).length);
  let cover = null;
  for (const extension of ['.png', '.jpg', '.jpeg']) if (!cover && await exists(stem + extension)) cover = stem + extension;
  return { id: nativeGames.gameId(entry.path), kind: 'native', title: entry.title, rom_path: entry.path, cover_art_path: cover };
}

// The window's lines: id, name, cover, file, kind. The ids are the ones the
// player's favourites and pictures are kept under: the title id when the game
// has one of its own.
function rows(library) {
  const hidden = new Set(library.hidden_game_ids || []);
  const seen = new Set(), out = [];
  const games = groupGames(library.games).sort((a, b) => a.title.toLowerCase().localeCompare(b.title.toLowerCase()));
  for (const game of games) {
    if ([game, ...(game.discs || [])].some(one => hidden.has(one.id))) continue;
    const disc = `${game.title_id}\0${game.title}`;
    if (game.title_id && seen.has(disc)) continue;
    seen.add(disc);
    let key = game.title_id || game.id;
    if (seen.has(key)) key = game.id;
    seen.add(key);
    const clean = field => String(field || '').replace(/[\t\n\x1f]/g, ' ');
    const fields = [key, game.title, game.cover_art_path, game.rom_path, game.kind].map(clean);
    // A game on several discs: every disc's file, for the dashboard to ask which.
    if (game.discs?.length > 1) fields.push(game.discs.map(disc => clean(disc.rom_path)).join('\x1f'));
    out.push(fields.join('\t'));
  }
  return out;
}

// The Xbox 360 games as the window knows them: its list's id for each.
function shown(library) {
  const games = library.games || [];
  return rows(library).map(line => line.split('\t')).flatMap(([id, , , file]) => {
    const game = games.find(one => one.rom_path === file && one.title_id);
    return game ? [{ id, title_id: game.title_id, rom_path: file }] : [];
  });
}

// Where the 1.x kept its library (Electron's folder for the player's settings).
function oldFolder({ platform = process.platform, env = process.env, home = os.homedir() } = {}) {
  if (platform === 'win32') return path.win32.join(env.APPDATA || path.win32.join(home, 'AppData', 'Roaming'), 'Xenia Dashboard');
  return path.posix.join(env.XDG_CONFIG_HOME || path.posix.join(home, '.config'), 'Xenia Dashboard');
}

async function sync({ data, old, platform = process.platform }) {
  const file = path.join(data, 'games.json');
  await fs.mkdir(data, { recursive: true });
  const library = await exists(file) ? await readJson(file) : await importFrom(old, data);
  const failed = [];
  const found = await scanner.scanDirectories(scanner.romFolders(library), undefined, folder => failed.push(folder));
  for (const game of found) {
    const name = library.game_names?.[game.id];
    if (name) Object.assign(game, { title: name, named: true });
  }
  const natives = [];
  for (const entry of nativeGames.entries(library)) if (await exists(entry.path)) natives.push(await nativeOf(entry));
  library.games = [...found, ...natives];
  for (const game of library.games) {
    game.cover_art_path = await coverOf(game, data);
    game.uses_fallback_art = !game.cover_art_path;
  }
  await scanner.saveLibrary(file, library);
  const lines = rows(library);
  await fs.writeFile(path.join(data, 'games.tsv'), lines.map(line => `${line}\n`).join(''));
  return { games: lines.length, failed };
}

module.exports = { sync, shown, oldFolder };

if (require.main === module) {
  sync({ data: process.argv[2], old: process.argv[3] || oldFolder() })
    .then(result => console.log(JSON.stringify(result)))
    .catch(error => { console.error(error.message); process.exitCode = 1; });
}
