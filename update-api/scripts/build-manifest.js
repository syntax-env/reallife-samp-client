#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { VALID_PLATFORMS, isValidPlatform, buildPlatformManifest } = require('../src/manifest');

const ROOT_DIR = path.resolve(__dirname, '..');
const STORAGE_DIR = process.env.STORAGE_DIR
  ? path.resolve(process.env.STORAGE_DIR)
  : path.join(ROOT_DIR, 'storage');
const MANIFESTS_DIR = path.join(ROOT_DIR, 'manifests');
const CONFIG_PATH = path.join(ROOT_DIR, 'config', 'versions.json');

function parseArgs(argv) {
  const args = { platform: 'all', src: null, version: null };
  for (let i = 2; i < argv.length; i++) {
    const a = argv[i];
    if ((a === '--platform' || a === '-p') && argv[i + 1]) args.platform = argv[++i].toLowerCase();
    else if ((a === '--src' || a === '-s') && argv[i + 1]) args.src = path.resolve(argv[++i]);
    else if ((a === '--version' || a === '-v') && argv[i + 1]) args.version = argv[++i];
  }
  return args;
}

async function main() {
  const args = parseArgs(process.argv);
  const targets = args.platform === 'all' ? VALID_PLATFORMS : [args.platform];
  for (const t of targets) {
    if (!isValidPlatform(t)) {
      console.error(`Invalid platform "${t}". Expected one of: ${VALID_PLATFORMS.join(', ')}, all`);
      process.exit(1);
    }
  }

  let cfg = null;
  if (fs.existsSync(CONFIG_PATH)) {
    cfg = JSON.parse(fs.readFileSync(CONFIG_PATH, 'utf8'));
  }

  for (const platform of targets) {
    const gamedataVersion = args.version || cfg?.platforms?.[platform]?.gamedataVersion ||
      new Date().toISOString().slice(0, 10).replace(/-/g, '.') + '.1';

    console.log(`[Manifest] Scanning ${platform} (version=${gamedataVersion})...`);
    const { manifest, outPath, etag } = await buildPlatformManifest({
      platform,
      storageDir: STORAGE_DIR,
      manifestsDir: MANIFESTS_DIR,
      gamedataVersion,
      customSrcDir: args.src,
    });

    if (cfg && cfg.platforms && cfg.platforms[platform]) {
      cfg.platforms[platform].gamedataVersion = manifest.gamedataVersion;
    }

    const mb = (manifest.totalBytes / (1024 * 1024)).toFixed(2);
    console.log(`[Manifest] Wrote ${outPath} (${manifest.totalFiles} files, ${mb} MB, etag=${etag})`);
  }

  if (cfg) {
    fs.writeFileSync(CONFIG_PATH, JSON.stringify(cfg, null, 2) + '\n', 'utf8');
  }
}

main().catch((err) => {
  console.error('[Manifest] Error:', err);
  process.exit(1);
});
