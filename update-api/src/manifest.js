'use strict';

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const VALID_PLATFORMS = ['windows', 'android', 'ios'];

const IGNORED_NAMES = new Set([
  '.DS_Store',
  'Thumbs.db',
  '.gitkeep',
  '.rl_manifest_cache.json',
]);

function isValidPlatform(platform) {
  return VALID_PLATFORMS.includes(platform);
}

function sha256File(filePath) {
  return new Promise((resolve, reject) => {
    const hash = crypto.createHash('sha256');
    const stream = fs.createReadStream(filePath);
    stream.on('error', reject);
    stream.on('data', (chunk) => hash.update(chunk));
    stream.on('end', () => resolve(hash.digest('hex')));
  });
}

function walkDir(rootDir, baseRel = '', out = []) {
  if (!fs.existsSync(rootDir)) return out;
  const entries = fs.readdirSync(rootDir, { withFileTypes: true });
  for (const entry of entries) {
    if (IGNORED_NAMES.has(entry.name) || entry.name.endsWith('.part')) continue;
    const absPath = path.join(rootDir, entry.name);
    const relPath = baseRel ? `${baseRel}/${entry.name}` : entry.name;
    if (entry.isDirectory()) {
      walkDir(absPath, relPath, out);
    } else if (entry.isFile()) {
      const stat = fs.statSync(absPath);
      out.push({ absPath, relPath, size: stat.size, mtimeMs: stat.mtimeMs });
    }
  }
  return out;
}

/**
 * Builds a SHA-256 gamedata manifest for a single platform by layering:
 *   1. storage/common/   (shared assets across all platforms)
 *   2. storage/<platform>/ (platform-specific overrides, e.g. .dxt vs .pvr)
 * Or a single custom source directory when `customSrcDir` is passed.
 */
async function buildPlatformManifest({
  platform,
  storageDir,
  manifestsDir,
  gamedataVersion,
  customSrcDir = null,
}) {
  if (!isValidPlatform(platform)) {
    throw new Error(`Unsupported platform: ${platform}`);
  }

  const fileMap = new Map();

  if (customSrcDir) {
    for (const item of walkDir(customSrcDir)) {
      fileMap.set(item.relPath, item);
    }
  } else {
    const commonDir = path.join(storageDir, 'common');
    const platDir = path.join(storageDir, platform);
    for (const item of walkDir(commonDir)) {
      fileMap.set(item.relPath, { ...item, layer: 'common' });
    }
    for (const item of walkDir(platDir)) {
      fileMap.set(item.relPath, { ...item, layer: platform });
    }
  }

  const sortedPaths = Array.from(fileMap.keys()).sort((a, b) => a.localeCompare(b));
  const files = [];
  let totalBytes = 0;

  for (const relPath of sortedPaths) {
    const entry = fileMap.get(relPath);
    const sha256 = await sha256File(entry.absPath);
    totalBytes += entry.size;
    files.push({
      path: relPath,
      size: entry.size,
      sha256,
      url: `/api/v1/files/${platform}/${relPath.split('/').map(encodeURIComponent).join('/')}`,
    });
  }

  const manifestObj = {
    platform,
    gamedataVersion: gamedataVersion || new Date().toISOString().slice(0, 10).replace(/-/g, '.'),
    generatedAt: new Date().toISOString(),
    totalFiles: files.length,
    totalBytes,
    files,
  };

  const jsonBody = JSON.stringify(manifestObj, null, 2);
  const etag = `"${crypto.createHash('sha256').update(jsonBody).digest('hex').slice(0, 32)}"`;

  fs.mkdirSync(manifestsDir, { recursive: true });
  const outPath = path.join(manifestsDir, `${platform}.json`);
  fs.writeFileSync(outPath, jsonBody, 'utf8');

  return { manifest: manifestObj, outPath, etag };
}

/**
 * Resolves a requested relative path inside storage/<platform>/ first,
 * falling back to storage/common/, with strict path-traversal protection.
 */
function resolveStorageFile(storageDir, platform, relPath) {
  if (!isValidPlatform(platform)) return null;
  const normalized = path.posix.normalize('/' + String(relPath || '').replace(/\\/g, '/')).replace(/^\/+/, '');
  if (!normalized || normalized.startsWith('..') || normalized.includes('\0')) {
    return null;
  }

  const candidates = [
    path.resolve(storageDir, platform, normalized),
    path.resolve(storageDir, 'common', normalized),
  ];
  const roots = [
    path.resolve(storageDir, platform) + path.sep,
    path.resolve(storageDir, 'common') + path.sep,
  ];

  for (let i = 0; i < candidates.length; i++) {
    if (candidates[i].startsWith(roots[i]) && fs.existsSync(candidates[i])) {
      const stat = fs.statSync(candidates[i]);
      if (stat.isFile()) {
        return { absPath: candidates[i], stat };
      }
    }
  }
  return null;
}

module.exports = {
  VALID_PLATFORMS,
  isValidPlatform,
  sha256File,
  buildPlatformManifest,
  resolveStorageFile,
};
