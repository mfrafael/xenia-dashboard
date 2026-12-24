// Xenia Dashboard - The dashboard updating itself.
//
// Releases are GitHub's, and nothing is used before its SHA-256 matches what
// GitHub published. The AppImage replaces its own file; an installed Windows
// copy starts the new installer, which waits for the app to close. Anything
// else is told of a new version. The new one starts the next time.
//
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawn } = require('node:child_process');
const releases = require('./xenia-releases');

const REPOSITORY = 'mfrafael/xenia-dashboard';
const APPIMAGE = 'Xenia-Dashboard.AppImage';
const setupName = version => `Xenia-Dashboard-${version}-Setup.exe`;
const VERSION = /^v?(\d+)\.(\d+)\.(\d+)(-.+)?$/;

// Numbers per part; a "-suffix" comes before the bare version.
function newer(latest, current) {
  const a = VERSION.exec(latest), b = VERSION.exec(current);
  if (!a || !b) return false;
  for (let i = 1; i <= 3; i++) if (+a[i] !== +b[i]) return +a[i] > +b[i];
  return !a[4] && !!b[4];
}

// Left running on its own: it outlives the dashboard it replaces.
const detached = (file, args) => spawn(file, args, { detached: true, stdio: 'ignore' }).on('error', () => {}).unref();

function createSelfUpdate({ current, platform = process.platform, folder = path.join(__dirname, '..'), env = process.env,
  request, download = releases.httpsFetcher, progress = () => {}, start = detached }) {
  const notice = (text, ...args) => ({ notice: { text, args } });
  // The AppImage this runs from, when its folder can be written; else ''.
  function own() {
    if (platform === 'win32') return '';
    const file = env.APPIMAGE || '';
    if (!path.isAbsolute(file)) return '';
    try { fs.accessSync(path.dirname(file), fs.constants.W_OK); return file; } catch { return ''; }
  }
  // The installer leaves its uninstaller beside the app; the portable has none.
  const installed = () => platform === 'win32' && fs.existsSync(path.join(folder, 'Uninstall.exe'));
  let waiting = ''; // the version whose installer is already waiting
  async function latest() {
    const json = JSON.parse((await request(`https://api.github.com/repos/${REPOSITORY}/releases/latest`, 2 * 1024 * 1024)).toString('utf8'));
    const version = String(json.tag_name || '').replace(/^v/, '');
    if (!newer(version, current)) return null;
    const asset = (json.assets || []).find(one => one.name === (platform === 'win32' ? setupName(version) : APPIMAGE));
    const digest = /^sha256:([0-9a-f]{64})$/.exec(asset?.digest || '');
    const address = `https://github.com/${REPOSITORY}/releases/download/`;
    const usable = digest && String(asset.browser_download_url).startsWith(address);
    return { version, asset: usable ? { url: asset.browser_download_url, size: asset.size, sha256: digest[1] } : null };
  }
  // install: put it in place, else only say so. asked: the player pressed for it.
  async function run({ install, asked }) {
    try {
      const found = await latest();
      if (!found) return asked ? notice('The dashboard is up to date') : {};
      const updated = () => notice('The dashboard was updated to {0}; it starts next time', found.version);
      if (waiting === found.version) return updated();
      const appimage = own(), setup = installed();
      if (!install || (!appimage && !setup) || !found.asset) return notice('A new version of the dashboard is available: {0}', found.version);
      const file = appimage || path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'xenia-dashboard-')), setupName(found.version));
      let shown = -1;
      await releases.download(found, file, { fetcher: download, timeoutMs: 15 * 60 * 1000, onProgress: ({ received, total }) => {
        const percent = Math.floor(received * 100 / total);
        if (asked && (percent >= shown + 5 || percent === 100)) { shown = percent; progress(`${percent}%`); }
      } });
      if (appimage) fs.chmodSync(file, 0o755);
      else {
        start(file, ['/S', '--updated']);
        waiting = found.version;
      }
      return updated();
    } catch (error) {
      // At the start, no network is not worth a word.
      return asked ? notice('The dashboard was not updated: {0}', error.message) : {};
    }
  }
  return { commands: {
    'app.update': ({ mode }) => run({ install: mode === 'auto', asked: false }),
    'app.install': () => run({ install: true, asked: true })
  } };
}

module.exports = { createSelfUpdate, newer };
