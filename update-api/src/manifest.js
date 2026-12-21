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
 *   - windows: storage/common/ -> storage/windows/
 *   - android: storage/common/ -> storage/mobile/ -> storage/android/
 *   - ios:     storage/common/ -> storage/mobile/ -> storage/ios/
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
    const layers = ['common'];
    if (platform === 'android' || platform === 'ios') {
      layers.push('mobile');
    }
    layers.push(platform);

    for (const layer of layers) {
      const dir = path.join(storageDir, layer);
      for (const item of walkDir(dir)) {
        fileMap.set(item.relPath, { ...item, layer });
      }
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
 * Resolves a requested relative path inside:
 *   - storage/<platform>/
 *   - storage/mobile/ (when platform is android or ios)
 *   - storage/common/
 * with strict path-traversal protection.
 */
function resolveStorageFile(storageDir, platform, relPath) {
  if (!isValidPlatform(platform)) return null;
  const normalized = path.posix.normalize('/' + String(relPath || '').replace(/\\/g, '/')).replace(/^\/+/, '');
  if (!normalized || normalized.startsWith('..') || normalized.includes('\0')) {
    return null;
  }

  const layers = [platform];
  if (platform === 'android' || platform === 'ios') {
    layers.push('mobile');
  }
  layers.push('common');

  for (const layer of layers) {
    const root = path.resolve(storageDir, layer) + path.sep;
    const candidate = path.resolve(storageDir, layer, normalized);
    if (candidate.startsWith(root) && fs.existsSync(candidate)) {
      const stat = fs.statSync(candidate);
      if (stat.isFile()) {
        return { absPath: candidate, stat };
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
