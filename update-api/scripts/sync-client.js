#!/usr/bin/env node
'use strict';

/**
 * Cross-platform CLI Auto-Updater & Gamedata Sync Client (great for Windows PC or testing).
 * Usage:
 *   node scripts/sync-client.js --api http://127.0.0.1:8080 --platform windows --dest ./gamedata --version 2.6.0
 */

const fs = require('fs');
const path = require('path');
const http = require('http');
const https = require('https');
const { sha256File } = require('../src/manifest');

function parseArgs(argv) {
  const args = {
    api: 'http://127.0.0.1:8080',
    platform: process.platform === 'win32' ? 'windows' : 'android',
    dest: path.resolve(process.cwd(), 'synced-gamedata'),
    version: '2.6.0',
    concurrency: 4,
  };
  for (let i = 2; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--api' && argv[i + 1]) args.api = argv[++i].replace(/\/+$/, '');
    else if (a === '--platform' && argv[i + 1]) args.platform = argv[++i].toLowerCase();
    else if (a === '--dest' && argv[i + 1]) args.dest = path.resolve(argv[++i]);
    else if (a === '--version' && argv[i + 1]) args.version = argv[++i];
    else if (a === '--concurrency' && argv[i + 1]) args.concurrency = Math.max(1, parseInt(argv[++i], 10) || 4);
  }
  return args;
}

function fetchJson(url) {
  return new Promise((resolve, reject) => {
    const mod = url.startsWith('https://') ? https : http;
    mod.get(url, (res) => {
      if (res.statusCode < 200 || res.statusCode >= 300) {
        res.resume();
        return reject(new Error(`HTTP ${res.statusCode} for ${url}`));
      }
      let data = '';
      res.setEncoding('utf8');
      res.on('data', (chunk) => { data += chunk; });
      res.on('end', () => {
        try { resolve(JSON.parse(data)); } catch (e) { reject(e); }
      });
    }).on('error', reject);
  });
}

function downloadWithResume(url, destFile, expectedSize) {
  return new Promise((resolve, reject) => {
    fs.mkdirSync(path.dirname(destFile), { recursive: true });
    const partFile = destFile + '.part';
    let existing = 0;
    if (fs.existsSync(partFile)) {
      const st = fs.statSync(partFile);
      if (st.size > 0 && st.size < expectedSize) existing = st.size;
      else fs.unlinkSync(partFile);
    }

    const mod = url.startsWith('https://') ? https : http;
    const headers = existing > 0 ? { Range: `bytes=${existing}-` } : {};
    const req = mod.get(url, { headers }, (res) => {
      if (res.statusCode === 206 && existing > 0) {
        const ws = fs.createWriteStream(partFile, { flags: 'a' });
        res.pipe(ws);
        ws.on('finish', () => { fs.renameSync(partFile, destFile); resolve(); });
        ws.on('error', reject);
      } else if (res.statusCode === 200) {
        const ws = fs.createWriteStream(partFile, { flags: 'w' });
        res.pipe(ws);
        ws.on('finish', () => { fs.renameSync(partFile, destFile); resolve(); });
        ws.on('error', reject);
      } else {
        res.resume();
        reject(new Error(`HTTP ${res.statusCode} downloading ${url}`));
      }
    });
    req.on('error', reject);
  });
}

async function main() {
  const args = parseArgs(process.argv);
  console.log(`[RL-Sync] Checking version at ${args.api} (platform=${args.platform}, current=${args.version})...`);
  const ver = await fetchJson(`${args.api}/api/v1/version?platform=${args.platform}&currentVersion=${encodeURIComponent(args.version)}`);
  console.log(`[RL-Sync] Server says: latest=${ver.latestVersion} min=${ver.minVersion} forceUpdate=${ver.forceUpdate} updateAvailable=${ver.updateAvailable} maintenance=${ver.maintenance}`);

  if (ver.maintenance) {
    console.error(`[RL-Sync] Maintenance active: ${ver.maintenanceMessage}`);
    process.exit(2);
  }
  if (ver.forceUpdate) {
    console.error(`[RL-Sync] Force update required! Download ${ver.latestVersion} from: ${ver.downloadUrl}`);
    process.exit(3);
  }

  const manifest = await fetchJson(ver.manifestUrl);
  console.log(`[RL-Sync] Manifest ${manifest.gamedataVersion}: ${manifest.totalFiles} files (${(manifest.totalBytes / 1048576).toFixed(2)} MB)`);

  const queue = [];
  for (const f of manifest.files) {
    const localPath = path.join(args.dest, f.path);
    if (fs.existsSync(localPath)) {
      const st = fs.statSync(localPath);
      if (st.size === f.size) {
        const hash = await sha256File(localPath);
        if (hash === f.sha256) continue;
      }
    }
    queue.push(f);
  }

  console.log(`[RL-Sync] ${queue.length} file(s) need download/update.`);
  let done = 0;
  async function worker() {
    while (queue.length > 0) {
      const f = queue.shift();
      const fileUrl = f.url.startsWith('http') ? f.url : `${args.api}${f.url}`;
      const localPath = path.join(args.dest, f.path);
      await downloadWithResume(fileUrl, localPath, f.size);
      const hash = await sha256File(localPath);
      if (hash !== f.sha256) {
        fs.unlinkSync(localPath);
        throw new Error(`SHA-256 mismatch for ${f.path}`);
      }
      done++;
      console.log(`[RL-Sync] [${done}] Verified ${f.path} (${f.size} bytes)`);
    }
  }

  await Promise.all(Array.from({ length: args.concurrency }, worker));
  console.log(`[RL-Sync] Gamedata synced and verified in ${args.dest}`);
}

main().catch((err) => {
  console.error('[RL-Sync] Failed:', err.message);
  process.exit(1);
});
