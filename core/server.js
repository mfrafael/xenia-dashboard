#!/usr/bin/env node
// Xenia Dashboard - Xenia's settings and patches for the window: a JSON request
// a line on stdin, a JSON answer a line on stdout.
//
//   {"cmd":"open","game":"<title id>"}          settings; no game: the system's
//   {"cmd":"set","game":..,"id":..,"choice":n}  or "text" for a free value
//   {"cmd":"patches","game":..}
//   {"cmd":"patch","game":..,"id":"patch:<name>","choice":0|1}
//   {"cmd":"download","game":..}                the game's patches, from GitHub
//   {"cmd":"optimized","game":..}               the community's settings for it
//   {"cmd":"apply","game":..}                   written into the game's own file
//   {"cmd":"content","game":..}, "pkg.<n>"      its DLC and title updates
//   {"cmd":"tu","game":..}                      its update, from XboxUnity
//   {"cmd":"updates","mode":"run"|"pause"|"off"}  who has one pending: {"updates":[ids]}
//   {"cmd":"achievements"|"about","game":..}    each player's, and its facts
//   {"cmd":"runner","game":..}, "run.<n>"       what runs a PC game's .exe
//   {"cmd":"versions"}, "movexenia" ("text")    Xenia itself (core/versions.js)
//   {"cmd":"app.update","mode"}, "app.install"   the dashboard (core/self-update.js)
//   {"cmd":"folders"}, "addfolder" ("text"), "unfolder.<n>", "rescan"
//                                              where the games are (core/folders.js)
//
// "reload":true beside a view: the games list was written again.
//
// Answer: {"view":{title, game, kind, categories:[{name, description,
// rows:[{id, label, description, choices, choice} or {.., text}]}]}} or
// {"error":"..."}. A row with neither is one to press. The window only shows
// labels and sends back which one was chosen; the values stay here.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const readline = require('node:readline');
// Node gives an address 250 ms to take a connection; XboxUnity's takes about
// that from far away, and its other address is often unreachable.
require('node:net').setDefaultAutoSelectFamilyAttemptTimeout?.(5000);
const xeniaConfig = require('./xenia-config');
const xeniaSettings = require('./xenia-settings');
const xeniaPatches = require('./xenia-patches');
const profiles = require('./profiles');
const optimizedSettings = require('./optimized-settings');
const { createVersions } = require('./versions');
const { createSelfUpdate } = require('./self-update');
const { createFolders } = require('./folders');
const { createContent } = require('./content');
const { createAbout } = require('./about');
const { createRunWith } = require('./run-with');
const { createUpdateCheck } = require('./update-check');
const { shown } = require('./library');
const { createTitleUpdates } = require('./title-updates');
const contentInstaller = require('./content-installer');

const tidy = number => Number(number.toFixed(4));
// The values a row steps through, with their names.
function choicesOf(item) {
  if (item.type === 'bool') return (item.options.length ? item.options : [{ value: false, label: 'Off' }, { value: true, label: 'On' }]).slice();
  let choices = item.options.map(option => ({ value: option.value, label: String(option.label) }));
  if (!choices.length && (item.type === 'int' || item.type === 'float')) {
    const step = item.step || 1;
    const ranged = item.min !== undefined && (item.max - item.min) / step <= 100;
    const from = ranged ? item.min : item.value - 5 * step, count = ranged ? Math.round((item.max - item.min) / step) : 10;
    for (let n = 0; n <= count; n++) {
      const value = tidy(from + n * step);
      if (ranged || value >= 0 || item.value < 0) choices.push({ value, label: String(value) });
    }
  }
  if (!choices.length) return null;
  if (!choices.some(choice => choice.value === item.value)) {
    choices.push({ value: item.value, label: String(item.value) });
    if (typeof item.value === 'number' && !item.options.length) choices.sort((a, b) => a.value - b.value);
  }
  return choices;
}

function createCore({ library, home = os.homedir(), platform = process.platform, xdgDataHome = process.env.XDG_DATA_HOME, request, fetcher = fetch, data = '', download, progress, pathEnv, say }) {
  const fetchBytes = request || (async (url, limit) => {
    const response = await fetch(url, { headers: { 'User-Agent': 'xenia-dashboard' } });
    if (!response.ok) throw Error(`Download failed (${response.status})`);
    const bytes = Buffer.from(await response.arrayBuffer());
    if (bytes.length > limit) throw Error('Download too large');
    return bytes;
  });
  const versions = createVersions({ library, data, home, platform, request: fetchBytes, download, progress });
  const folders = createFolders({ library, data });
  const content = createContent({ progress, request: fetchBytes, data: data || path.dirname(library) });
  const about = createAbout({ request: fetchBytes, data: data || path.dirname(library) });
  const runWith = createRunWith({ library, data, home, pathEnv });
  const readLibrary = () => {
    try { return JSON.parse(fs.readFileSync(library, 'utf8')); }
    catch { throw Error('No Xenia Dashboard library was found.'); }
  };
  function location(data) {
    const executable = versions.executable() || data.xenia_executable;
    if (!executable) throw Error('No Xenia is set up yet.');
    const wine = platform === 'linux' && data.runner !== 'native' && /\.exe$/i.test(executable);
    const found = xeniaConfig.locate({ executable, platform, home, documents: path.join(home, 'Documents'), xdgDataHome, existing: fs.existsSync });
    if (!found || (wine && found.storage !== path.dirname(executable)))
      throw Error('Xenia runs inside Wine here: put an empty portable.txt next to it so its settings can be reached.');
    return found;
  }
  function gameOf(data, id) {
    if (!id) return null;
    const game = (data.games || []).find(one => one.title_id === id || one.id === id);
    if (!game || !/^[0-9A-F]{8}$/.test(game.title_id || '')) throw Error('This game has no title ID, so Xenia cannot match settings to it.');
    return { id, title: (data.game_names || {})[game.title_id] || game.title, title_id: game.title_id };
  }
  async function files(id) {
    const data = readLibrary(), where = location(data), game = gameOf(data, id);
    let global;
    try { global = await xeniaConfig.read(where.file); }
    catch (error) {
      if (error.code === 'ENOENT') throw Error(`Xenia has not created ${path.basename(where.file)} yet. Start any game once, then come back.`);
      throw error;
    }
    const gameFile = game ? path.join(where.storage, 'config', `${game.title_id}.config.toml`) : null;
    const root = xeniaConfig.get(xeniaConfig.parse(global), 'Storage', 'content_root')?.value;
    const contentRoot = root && path.isAbsolute(root) ? root : path.join(where.storage, 'content');
    let list = [];
    try { list = await profiles.list(contentRoot); } catch { /* No profiles to offer. */ }
    return { where, game, global, content: contentRoot, gameFile, override: gameFile ? await xeniaConfig.readOptional(gameFile) : '', profiles: list };
  }
  const payload = state => xeniaSettings.payload(state.global, state.override, { platform, game: state.game, profiles: state.profiles });
  function settingRow(item, game) {
    const row = { id: item.id, label: item.label, description: (item.description || '').replace(/\s+/g, ' ').trim() };
    const choices = choicesOf(item);
    if (!choices) return { ...row, text: String(item.value ?? '') };
    const at = choices.findIndex(choice => choice.value === item.value);
    if (!game) return { ...row, choices: choices.map(choice => choice.label), choice: at };
    const followed = choices.find(choice => choice.value === item.system_value)?.label ?? String(item.system_value);
    return { ...row, choices: [`System (${followed})`, ...choices.map(choice => choice.label)], choice: item.overridden ? at + 1 : 0 };
  }
  function view(state) {
    const data = payload(state);
    const category = (name, description, items) => ({ name, description, rows: items.map(item => settingRow(item, state.game)) });
    return { view: { title: state.game?.title || '', game: state.game?.id || '', kind: 'settings', categories: [
      ...data.categories.map(one => category(one.label, one.description, one.items)),
      ...data.advanced.map(one => category(`Advanced: ${one.label}`, 'Every setting Xenia has in this section', one.items))
    ] } };
  }
  async function set({ game, id, choice, text }) {
    const state = await files(game), data = payload(state);
    const item = [...data.categories, ...data.advanced].flatMap(one => one.items).find(one => one.id === id);
    if (!item) throw Error('Unknown Xenia setting');
    if (state.game && choice === 0 && text === undefined) {
      state.override = xeniaSettings.reset(state.global, state.override, id);
    } else {
      const value = text !== undefined ? text : choicesOf(item)?.[state.game ? choice - 1 : choice]?.value;
      if (value === undefined) throw Error('Unknown choice');
      const result = xeniaSettings.apply(state.global, state.override, id, value, state.game, state.profiles);
      if (state.game) state.override = result.override;
      else { await xeniaConfig.write(state.where.file, result.global); state.global = result.global; }
    }
    if (state.game) {
      if (state.override) await xeniaConfig.write(state.gameFile, state.override);
      else await xeniaConfig.remove(state.gameFile);
    }
    return view(state);
  }
  async function patches(id) {
    const data = readLibrary(), where = location(data), game = gameOf(data, id);
    if (!game) throw Error('Choose a game first');
    const found = await xeniaPatches.list(where.storage, game.title_id);
    const rows = found.patches.map(patch => ({ id: `patch:${patch.name}`, label: patch.name, description: patch.desc || '', choices: ['Off', 'On'], choice: patch.enabled ? 1 : 0 }));
    rows.push({ id: 'download', label: 'Download patches', description: 'The patches for this game, from xenia-canary/game-patches' });
    return { view: { title: game.title, game: id, kind: 'patches', categories: [{ name: 'Patches', description: '', rows }] } };
  }
  // What the community suggests for a game: shown, and written only on "apply".
  async function optimized(id, write) {
    const state = await files(id);
    if (!state.game) throw Error('Choose a game first');
    const found = await optimizedSettings.fetchSettings(state.game.title_id, fetcher);
    let plan = found ? optimizedSettings.plan(state.global, state.override, found.text) : null;
    if (write && plan?.changes.length) {
      state.override = optimizedSettings.apply(state.override, plan.changes);
      await xeniaConfig.write(state.gameFile, state.override);
      plan = optimizedSettings.plan(state.global, state.override, found.text);
    }
    const shown = value => (typeof value === 'boolean' ? (value ? 'On' : 'Off') : String(value));
    const rows = (plan?.changes || []).map(change => ({ id: `change:${change.section}.${change.key}`, label: change.key, description: change.note, choices: [`${shown(change.from)} → ${shown(change.to)}`], choice: 0 }));
    if (rows.length) rows.push({ id: 'apply', label: 'Apply to this game', description: 'Only this game changes. Xenia Settings on the game can undo each one' });
    else rows.push({ id: 'none', label: found ? 'Already applied' : 'None for this game yet', description: 'From xenia-manager/optimized-settings' });
    return { view: { title: state.game.title, game: id, kind: 'optimized', categories: [{ name: 'Optimized settings', description: '', rows }] } };
  }
  // What core/content.js needs of a game.
  async function contentOf(id) {
    const state = await files(id);
    if (!state.game) throw Error('Choose a game first');
    const known = readLibrary(), entry = (known.games || []).find(one => one.title_id === state.game.title_id);
    const language = Number(xeniaConfig.get(xeniaConfig.parse(state.global), 'XConfig', 'user_language')?.value) || 0;
    return { game: state.game, path: entry?.rom_path, folders: known.rom_directories || [], content: state.content, language };
  }
  const app = createSelfUpdate({ current: fs.readFileSync(path.join(__dirname, '..', 'VERSION'), 'utf8').trim(),
    request: fetchBytes, download, progress });
  // Beside the requests, so no page waits on it; a finder of its own, as the
  // content page remembers what it offered.
  const finder = createTitleUpdates({ request: fetchBytes, data: data || path.dirname(library) });
  const updates = createUpdateCheck({ data: data || path.dirname(library), say: ids => say?.(ids),
    games: () => { try { return shown(readLibrary()); } catch { return []; } },
    find: finder.find,
    installed: async titleId => contentInstaller.listInstalled((await files('')).content, titleId) });
  async function run(message) {
    if (folders.handles(message.cmd)) return folders.run(message);
    if (Object.hasOwn(app.commands, message.cmd)) return app.commands[message.cmd](message);
    if (Object.hasOwn(versions.commands, message.cmd)) return versions.commands[message.cmd](message);
    if (message.cmd === 'set' && String(message.id).startsWith('xenia:')) return versions.set(message);
    const pkg = /^pkg\.(\d+)$/.exec(message.cmd);
    if (pkg) return content.install(await contentOf(message.game), Number(pkg[1])).finally(() => updates.run());
    const run = /^run\.(\d+)$/.exec(message.cmd);
    if (run) return runWith.choose(message.game, Number(run[1]));
    switch (message.cmd) {
      case 'runner': return runWith.view(message.game);
      case 'content': return content.view(await contentOf(message.game));
      case 'tu': return content.update(await contentOf(message.game)).finally(() => updates.run());
      case 'achievements': return about.achievements(await contentOf(message.game));
      case 'about': return about.about(await contentOf(message.game));
      case 'open': return view(await files(message.game));
      case 'set': return set(message);
      case 'patches': return patches(message.game);
      case 'patch': {
        const data = readLibrary(), game = gameOf(data, message.game);
        await xeniaPatches.toggle(location(data).storage, game.title_id, String(message.id).replace(/^patch:/, ''), message.choice === 1);
        return patches(message.game);
      }
      case 'download': {
        const data = readLibrary(), game = gameOf(data, message.game);
        await xeniaPatches.download(location(data).storage, game.title_id, fetchBytes);
        return patches(message.game);
      }
      case 'optimized': return optimized(message.game, false);
      case 'apply': return optimized(message.game, true);
      case 'none': return optimized(message.game, false);
      default: throw Error('Unknown request');
    }
  }
  return { handle: message => run(message).catch(error => ({ error: error.message })), updates: updates.run };
}

module.exports = { createCore, choicesOf };

if (require.main === module) {
  const say = answer => process.stdout.write(`${JSON.stringify(answer)}\n`);
  const core = createCore({ library: process.argv[2] || path.join(process.argv[3] || '.', 'games.json'), data: process.argv[3] || '',
    home: process.env.XENIA_HOME || os.homedir(), progress: progress => say({ progress }),
    say: updates => say({ updates }) });
  let queue = Promise.resolve();
  // One at a time: a file is never written by two requests at once.
  readline.createInterface({ input: process.stdin }).on('line', line => {
    queue = queue.then(async () => {
      let message;
      try { message = JSON.parse(line); } catch { message = {}; }
      // Answered as it goes, by lines of its own.
      if (message.cmd === 'updates') { core.updates(message.mode); return; }
      // A download of the dashboard is long: no page waits behind it.
      if (String(message.cmd).startsWith('app.')) { core.handle(message).then(say); return; }
      say(await core.handle(message));
    });
  });
}
