// Xenia Dashboard - Starts a game.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
// usage: node launch.js <data folder> <id> [<disc's file>] [--show]
// Xbox 360 games go to Xenia, PC games straight (on Linux, Wine or Proton for
// an .exe). What to run comes from <data>/games.json (library.js).
'use strict';
const crypto = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawn } = require('node:child_process');

const read = (file, fallback) => { try { return fs.readFileSync(file, 'utf8'); } catch { return fallback; } };
const json = (file, fallback) => { try { return JSON.parse(fs.readFileSync(file, 'utf8')); } catch { return fallback; } };

// The file and kind of the game asked for.
function find(data, wanted, asked) {
  for (const line of read(path.join(data, 'games.tsv'), '').split('\n')) {
    const fields = line.split('\t');
    if (fields[0] !== wanted) continue;
    const discs = fields[5] ? fields[5].split('\x1f') : [];
    // The window writes "/" where Windows' own paths have "\\".
    const same = file => file.replace(/\\/g, '/');
    return { file: (asked && discs.find(one => same(one) === same(asked))) || fields[3], kind: fields[4] };
  }
  // A game the player added: the app made its id and noted its file.
  if (wanted.startsWith('pc')) {
    for (const line of read(path.join(data, 'pc-ids.txt'), '').split('\n')) {
      const [id, file] = line.split('\t');
      if (id === wanted && file) return { file, kind: 'native' };
    }
  }
  return null;
}

// Where a .exe inside a Wine prefix (Lutris and such) keeps its prefix.
function prefixOf(folder) {
  for (let at = folder; at !== path.dirname(at); at = path.dirname(at))
    if (path.basename(at) === 'drive_c') return path.dirname(at);
  return '';
}

// What to run, where, and what to add to the environment.
function plan({ data, id, file, kind, library, platform = process.platform, home = os.homedir(), env = process.env }) {
  const windows = platform === 'win32';
  const paths = windows ? path.win32 : path.posix;
  // The window writes "/"; cmd does not take it.
  if (windows) file = paths.normalize(file);
  const extra = {};
  const ext = paths.extname(file).toLowerCase();
  let runner = library.runner || 'wine';
  const before = library.runner_args || [];
  if (kind !== 'native') {
    // The one chosen in versions.js, else the library's.
    const xenia = json(path.join(data, 'xenia.json'), {}).executable || library.xenia_executable;
    // Xenia writes its log where it can be watched (see watch).
    const log = path.join(path.resolve(data), 'xenia-session.log');
    let command = [xenia, '--fullscreen', `--log_file=${log}`, '--log_level=2', file];
    if (!windows && xenia.toLowerCase().endsWith('.exe') && runner !== 'native') command = [runner, ...before, ...command];
    return { cwd: paths.dirname(xenia), command, env: extra, native: false, log };
  }
  const cwd = paths.dirname(file);
  const result = command => ({ cwd, command, env: extra, native: true });
  if (windows) {
    if (ext === '.bat' || ext === '.cmd') return result(['cmd', '/d', '/c', file]);
    if (ext === '.lnk') return result(['cmd', '/d', '/c', 'start', '', '/wait', file]);
    return result([file]);
  }
  // "Run with", chosen on the game's More menu (run-with.js).
  const picked = json(path.join(data, 'runners.json'), {})[id];
  let entry = (library.native_games || []).find(e => e.path === file);
  const chosen = picked || entry?.runner || runner;
  if (picked && paths.basename(picked) !== 'proton') entry = entry || { path: file }; // a Wine: no umu
  if (ext === '.exe' && !entry) {
    // A game the player added: Proton through umu-run.
    let prefix = prefixOf(cwd);
    if (prefix) {
      for (const line of read(path.join(prefix, 'config_info'), '').split('\n')) {
        const proton = line.split('/files/')[0];
        if (line.includes('/files/') && fs.existsSync(path.join(proton, 'proton'))) {
          extra.PROTONPATH = proton;
          break;
        }
      }
    } else {
      prefix = path.join(path.resolve(data), 'prefixes', id);
      fs.mkdirSync(prefix, { recursive: true });
    }
    extra.WINEPREFIX = prefix;
    if (!env.GAMEID) extra.GAMEID = 'umu-default';
    if (picked) extra.PROTONPATH = paths.dirname(picked);
    return result(['umu-run', file]);
  }
  if (ext === '.exe') {
    const run = chosen === 'native' ? 'wine' : chosen;
    if (paths.basename(run) !== 'proton') return result([run, ...before, file]);
    const key = crypto.createHash('sha256').update(path.resolve(file)).digest('hex').slice(0, 20);
    const prefix = path.join(home, '.config', 'Xenia Dashboard', 'proton-prefixes', key);
    fs.mkdirSync(prefix, { recursive: true });
    extra.STEAM_COMPAT_DATA_PATH = prefix;
    extra.STEAM_COMPAT_CLIENT_INSTALL_PATH = path.join(home, '.local', 'share', 'Steam');
    return result([run, 'run', file]);
  }
  if (ext === '.sh' && read(file, '').slice(0, 2) !== '#!') return result(['sh', file]);
  return result([file]);
}

// Ends a game and what it started (the AppImage runtime, Wine).
function end(child, force) {
  if (process.platform === 'win32') spawn('taskkill', ['/t', ...(force ? ['/f'] : []), '/pid', String(child.pid)], { stdio: 'ignore' });
  else {
    try { process.kill(-child.pid, force ? 'SIGKILL' : 'SIGTERM'); } catch { /* already gone */ }
  }
}

// Runs it and waits. "Return to Arcade" in a game leaves Xenia open on its own
// game list; the dashboard is that list, so Xenia is closed when its log says so.
function run({ cwd, command, env, native, log }) {
  if (!native) fs.writeFileSync(log, '');
  return new Promise(done => {
    const child = spawn(command[0], command.slice(1), {
      cwd, env: { ...process.env, ...env }, stdio: 'inherit',
      // Its own group, to end it whole.
      detached: process.platform !== 'win32' && !native,
    });
    let seen = 0, tail = '', left = false, watching;
    child.on('error', error => { console.error(error.message); clearInterval(watching); done(127); });
    child.on('exit', (code, signal) => {
      clearInterval(watching);
      done(left ? 0 : signal ? 128 + os.constants.signals[signal] : code);
    });
    if (native) return;
    watching = setInterval(() => {
      let text;
      try {
        const size = fs.statSync(log).size;
        if (size < seen) { seen = 0; tail = ''; }
        const piece = Buffer.alloc(Math.min(size - seen, 1 << 20));
        const file = fs.openSync(log, 'r');
        const got = fs.readSync(file, piece, 0, piece.length, seen);
        fs.closeSync(file);
        seen += got;
        text = tail + piece.toString('latin1', 0, got);
      } catch { return; }
      tail = text.slice(-64);
      if (!left && text.includes('KernelState::ExitToDashboard')) {
        left = true;
        end(child, false);
        setTimeout(() => end(child, true), 1500).unref();
      }
    }, 100);
  });
}

async function main(argv) {
  const show = argv.includes('--show');
  const [data, id, disc] = argv.filter(a => a !== '--show');
  const game = find(data, id, disc);
  if (!game) throw new Error(`unknown game: ${id}`);
  const what = plan({ data, id, ...game, library: JSON.parse(fs.readFileSync(path.join(data, 'games.json'), 'utf8')) });
  if (show) {
    const { WINEPREFIX, PROTONPATH } = what.env;
    console.log(JSON.stringify({ cwd: what.cwd, command: what.command, env: { WINEPREFIX, PROTONPATH } }));
    return 0;
  }
  if (process.platform !== 'win32' && what.command.length === 1) {
    try { fs.accessSync(what.command[0], fs.constants.X_OK); }
    catch { fs.chmodSync(what.command[0], fs.statSync(what.command[0]).mode | 0o100); }
  }
  return run(what);
}

module.exports = { plan };
if (require.main === module) main(process.argv.slice(2)).then(code => process.exit(code), error => { console.error(error.message); process.exit(1); });
