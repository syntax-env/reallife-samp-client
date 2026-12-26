'use strict';

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const express = require('express');
const cors = require('cors');

const { compareSemver } = require('./semver');
const {
  VALID_PLATFORMS,
  isValidPlatform,
  buildPlatformManifest,
  resolveStorageFile,
} = require('./manifest');

// Lightweight .env loader (zero external dotenv dependency required)
function loadDotEnv(envPath) {
  if (!fs.existsSync(envPath)) return;
  const lines = fs.readFileSync(envPath, 'utf8').split(/\r?\n/);
  for (const raw of lines) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    const eq = line.indexOf('=');
    if (eq <= 0) continue;
    const key = line.slice(0, eq).trim();
    const val = line.slice(eq + 1).trim().replace(/^["']|["']$/g, '');
    if (!(key in process.env)) process.env[key] = val;
  }
}

const ROOT_DIR = path.resolve(__dirname, '..');
loadDotEnv(path.join(ROOT_DIR, '.env'));

const PORT = parseInt(process.env.PORT || process.env.SERVER_PORT || '8080', 10);
const HOST = process.env.HOST || '0.0.0.0';
const PUBLIC_BASE_URL = (process.env.PUBLIC_BASE_URL || '').replace(/\/+$/, '');
const ADMIN_TOKEN = process.env.ADMIN_TOKEN || '';
const CONFIG_PATH = path.join(ROOT_DIR, 'config', 'versions.json');
const MANIFESTS_DIR = path.join(ROOT_DIR, 'manifests');
const STORAGE_DIR = process.env.STORAGE_DIR
  ? path.resolve(process.env.STORAGE_DIR)
  : path.join(ROOT_DIR, 'storage');
const RELEASES_DIR = path.join(STORAGE_DIR, 'releases');

const RELEASE_MIME = {
  '.apk': 'application/vnd.android.package-archive',
  '.ipa': 'application/octet-stream',
  '.exe': 'application/octet-stream',
  '.zip': 'application/zip',
  '.plist': 'application/xml',
};

const RELEASE_EXT_BY_PLATFORM = {
  windows: '.exe',
  android: '.apk',
  ios: '.ipa',
};

const releaseShaCache = new Map();

function getReleaseSha256(absPath, stat) {
  const key = `${absPath}:${stat.size}:${Math.trunc(stat.mtimeMs)}`;
  if (releaseShaCache.has(key)) return releaseShaCache.get(key);
  const hash = crypto.createHash('sha256').update(fs.readFileSync(absPath)).digest('hex');
  releaseShaCache.set(key, hash);
  return hash;
}

function findPlatformReleaseFile(platform, requestedName) {
  if (!isValidPlatform(platform)) return null;
  const platDir = path.join(RELEASES_DIR, platform);
  if (!fs.existsSync(platDir)) return null;

  if (requestedName) {
    const safeName = path.basename(String(requestedName));
    if (!safeName || safeName === '.' || safeName === '..') return null;
    const absPath = path.join(platDir, safeName);
    if (!fs.existsSync(absPath)) return null;
    const stat = fs.statSync(absPath);
    if (!stat.isFile()) return null;
    return { absPath, filename: safeName, stat };
  }

  // Pick newest matching installer file in storage/releases/<platform>/
  const wantExt = RELEASE_EXT_BY_PLATFORM[platform] || '';
  const entries = fs.readdirSync(platDir)
    .filter((f) => !f.startsWith('.') && (!wantExt || f.toLowerCase().endsWith(wantExt)))
    .map((f) => {
      const absPath = path.join(platDir, f);
      const stat = fs.statSync(absPath);
      return stat.isFile() ? { absPath, filename: f, stat } : null;
    })
    .filter(Boolean)
    .sort((a, b) => b.stat.mtimeMs - a.stat.mtimeMs);
  return entries[0] || null;
}

function sendRangeFile(req, res, absPath, stat, contentType, downloadName) {
  const total = stat.size;
  const etag = `W/"${stat.size}-${Math.trunc(stat.mtimeMs)}"`;

  res.setHeader('Accept-Ranges', 'bytes');
  res.setHeader('ETag', etag);
  res.setHeader('Cache-Control', 'public, max-age=300');
  res.setHeader('Content-Type', contentType || 'application/octet-stream');
  if (downloadName) {
    res.setHeader('Content-Disposition', `attachment; filename="${downloadName.replace(/"/g, '')}"`);
  }

  const rangeHeader = req.headers.range;
  if (rangeHeader) {
    const match = /^bytes=(\d*)-(\d*)$/.exec(rangeHeader.trim());
    if (!match) {
      res.setHeader('Content-Range', `bytes */${total}`);
      return res.status(416).end();
    }
    let start = match[1] ? parseInt(match[1], 10) : 0;
    let end = match[2] ? parseInt(match[2], 10) : total - 1;
    if (!match[1] && match[2]) {
      start = Math.max(0, total - end);
      end = total - 1;
    }
    if (start >= total || end >= total || start > end) {
      res.setHeader('Content-Range', `bytes */${total}`);
      return res.status(416).end();
    }

    res.status(206);
    res.setHeader('Content-Range', `bytes ${start}-${end}/${total}`);
    res.setHeader('Content-Length', String(end - start + 1));
    const rs = fs.createReadStream(absPath, { start, end });
    res.on('close', () => rs.destroy());
    rs.on('error', () => {
      if (!res.headersSent) res.status(500).end();
      else res.destroy();
    });
    return rs.pipe(res);
  }

  res.status(200);
  res.setHeader('Content-Length', String(total));
  const rs = fs.createReadStream(absPath);
  res.on('close', () => rs.destroy());
  rs.on('error', () => {
    if (!res.headersSent) res.status(500).end();
    else res.destroy();
  });
  return rs.pipe(res);
}

function readVersionsConfig() {
  return JSON.parse(fs.readFileSync(CONFIG_PATH, 'utf8'));
}

function writeVersionsConfig(cfg) {
  fs.writeFileSync(CONFIG_PATH, JSON.stringify(cfg, null, 2) + '\n', 'utf8');
}

function loadManifestInfo(platform) {
  const manifestPath = path.join(MANIFESTS_DIR, `${platform}.json`);
  if (!fs.existsSync(manifestPath)) return null;
  const raw = fs.readFileSync(manifestPath, 'utf8');
  const etag = `"${crypto.createHash('sha256').update(raw).digest('hex').slice(0, 32)}"`;
  const parsed = JSON.parse(raw);
  return { raw, etag, parsed };
}

function requireAdmin(req, res, next) {
  if (!ADMIN_TOKEN || ADMIN_TOKEN === 'change-me-to-a-long-random-secret') {
    return res.status(503).json({
      error: 'admin_disabled',
      message: 'Set a strong ADMIN_TOKEN in .env to enable admin endpoints.',
    });
  }
  const auth = req.headers.authorization || '';
  const token = auth.startsWith('Bearer ') ? auth.slice(7).trim() : '';
  if (!token || token.length !== ADMIN_TOKEN.length ||
      !crypto.timingSafeEqual(Buffer.from(token), Buffer.from(ADMIN_TOKEN))) {
    return res.status(401).json({ error: 'unauthorized' });
  }
  return next();
}

const app = express();
app.disable('x-powered-by');
app.use(cors());
app.use(express.json({ limit: '1mb' }));

// Health check & platform manifest summary
app.get('/api/v1/health', (req, res) => {
  const cfg = readVersionsConfig();
  const platforms = {};
  for (const p of VALID_PLATFORMS) {
    const info = loadManifestInfo(p);
    platforms[p] = {
      latestVersion: cfg.platforms?.[p]?.latestVersion || '0.0.0',
      minVersion: cfg.platforms?.[p]?.minVersion || '0.0.0',
      gamedataVersion: info?.parsed?.gamedataVersion || cfg.platforms?.[p]?.gamedataVersion || '',
      manifestReady: Boolean(info),
      totalFiles: info?.parsed?.totalFiles || 0,
      totalBytes: info?.parsed?.totalBytes || 0,
    };
  }
  res.json({
    ok: true,
    maintenance: cfg.maintenance || { enabled: false, message: '' },
    platforms,
    uptimeSec: Math.round(process.uptime()),
  });
});

// Version Controller endpoint (all platforms: windows, android, ios)
app.get('/api/v1/version', (req, res) => {
  const platform = String(req.query.platform || '').toLowerCase().trim();
  const currentVersion = String(req.query.currentVersion || '0.0.0').trim();

  if (!isValidPlatform(platform)) {
    return res.status(400).json({
      error: 'invalid_platform',
      message: `platform must be one of: ${VALID_PLATFORMS.join(', ')}`,
    });
  }

  const cfg = readVersionsConfig();
  const pCfg = cfg.platforms?.[platform];
  if (!pCfg) {
    return res.status(404).json({ error: 'platform_not_configured' });
  }

  const manifestInfo = loadManifestInfo(platform);
  const latestVersion = pCfg.latestVersion || '1.0.0';
  const minVersion = pCfg.minVersion || '1.0.0';
  const requireLatest = pCfg.requireLatest !== false;
  const isOlderThanLatest = compareSemver(currentVersion, latestVersion) < 0;
  const forceUpdate = (compareSemver(currentVersion, minVersion) < 0) || (requireLatest && isOlderThanLatest);
  const updateAvailable = forceUpdate || isOlderThanLatest;

  const baseUrl = PUBLIC_BASE_URL || `${req.protocol}://${req.get('host')}`;
  const releaseFile = findPlatformReleaseFile(platform, null);
  let rawDownloadUrl = (pCfg.downloadUrl || '').trim();
  if (!rawDownloadUrl && releaseFile) {
    rawDownloadUrl = `/api/v1/releases/${platform}/${encodeURIComponent(releaseFile.filename)}`;
  }
  const downloadUrl = rawDownloadUrl.startsWith('/')
    ? `${baseUrl}${rawDownloadUrl}`
    : rawDownloadUrl;
  let releaseSha = (pCfg.sha256 || '').trim();
  if (!releaseSha && releaseFile) {
    try {
      releaseSha = getReleaseSha256(releaseFile.absPath, releaseFile.stat);
    } catch (_) {}
  }

  return res.json({
    platform,
    currentVersion,
    latestVersion,
    minVersion,
    updateAvailable,
    forceUpdate,
    changelog: pCfg.changelog || '',
    downloadUrl,
    sha256: releaseSha,
    releaseFilename: releaseFile?.filename || '',
    releaseBytes: releaseFile?.stat?.size || 0,
    maintenance: Boolean(cfg.maintenance?.enabled),
    maintenanceMessage: cfg.maintenance?.message || '',
    serverHost: cfg.server?.host || '127.0.0.1',
    serverPort: cfg.server?.port || 7777,
    serverName: cfg.server?.name || 'Real Life Roleplay',
    gamedataVersion: manifestInfo?.parsed?.gamedataVersion || pCfg.gamedataVersion || '',
    manifestUrl: `${baseUrl}/api/v1/manifest/${platform}`,
    totalFiles: manifestInfo?.parsed?.totalFiles || 0,
    totalBytes: manifestInfo?.parsed?.totalBytes || 0,
  });
});

// Per-platform SHA-256 gamedata manifest (supports If-None-Match / ETag)
app.get('/api/v1/manifest/:platform', (req, res) => {
  const platform = String(req.params.platform || '').toLowerCase().trim();
  if (!isValidPlatform(platform)) {
    return res.status(400).json({ error: 'invalid_platform' });
  }

  const info = loadManifestInfo(platform);
  if (!info) {
    return res.status(404).json({
      error: 'manifest_not_found',
      message: `Run "npm run manifest" to generate manifests/${platform}.json`,
    });
  }

  res.setHeader('ETag', info.etag);
  res.setHeader('Cache-Control', 'public, max-age=30');
  if (req.headers['if-none-match'] === info.etag) {
    return res.status(304).end();
  }
  res.type('application/json').send(info.raw);
});

// Self-hosted release installer downloads (APK / IPA / EXE — zero GitHub needed)
app.get('/api/v1/releases/:platform', (req, res) => {
  const platform = String(req.params.platform || '').toLowerCase().trim();
  const found = findPlatformReleaseFile(platform, null);
  if (!found) {
    return res.status(404).json({ error: 'release_not_found', platform });
  }
  const ext = path.extname(found.filename).toLowerCase();
  return sendRangeFile(req, res, found.absPath, found.stat, RELEASE_MIME[ext], found.filename);
});

app.get('/api/v1/releases/:platform/:filename', (req, res) => {
  const platform = String(req.params.platform || '').toLowerCase().trim();
  const found = findPlatformReleaseFile(platform, req.params.filename);
  if (!found) {
    return res.status(404).json({ error: 'release_not_found', platform });
  }
  const ext = path.extname(found.filename).toLowerCase();
  return sendRangeFile(req, res, found.absPath, found.stat, RELEASE_MIME[ext], found.filename);
});

// Resumable file download endpoint with HTTP Range support (RFC 7233)
app.get('/api/v1/files/:platform/*', (req, res) => {
  const platform = String(req.params.platform || '').toLowerCase().trim();
  const relPath = req.params[0] || '';
  const resolved = resolveStorageFile(STORAGE_DIR, platform, relPath);
  if (!resolved) {
    return res.status(404).json({ error: 'file_not_found' });
  }

  return sendRangeFile(req, res, resolved.absPath, resolved.stat, 'application/octet-stream', null);
});

// Admin: update platform version / forceUpdate floor / maintenance live
app.put('/api/v1/admin/version/:platform', requireAdmin, (req, res) => {
  const platform = String(req.params.platform || '').toLowerCase().trim();
  if (!isValidPlatform(platform)) {
    return res.status(400).json({ error: 'invalid_platform' });
  }

  const cfg = readVersionsConfig();
  cfg.platforms = cfg.platforms || {};
  const cur = cfg.platforms[platform] || {};
  const body = req.body || {};

  const allowed = ['latestVersion', 'minVersion', 'gamedataVersion', 'downloadUrl', 'sha256', 'changelog'];
  for (const key of allowed) {
    if (typeof body[key] === 'string') {
      cur[key] = body[key];
    }
  }
  if (typeof body.requireLatest === 'boolean') {
    cur.requireLatest = body.requireLatest;
  }
  cfg.platforms[platform] = cur;

  if (body.maintenance && typeof body.maintenance === 'object') {
    cfg.maintenance = {
      enabled: Boolean(body.maintenance.enabled),
      message: typeof body.maintenance.message === 'string'
        ? body.maintenance.message
        : (cfg.maintenance?.message || ''),
    };
  }
  if (body.server && typeof body.server === 'object') {
    cfg.server = {
      host: typeof body.server.host === 'string' ? body.server.host : (cfg.server?.host || '127.0.0.1'),
      port: Number.isInteger(body.server.port) ? body.server.port : (cfg.server?.port || 7777),
      name: typeof body.server.name === 'string' ? body.server.name : (cfg.server?.name || 'Real Life Roleplay'),
    };
  }

  writeVersionsConfig(cfg);
  return res.json({ ok: true, platform, config: cfg.platforms[platform], maintenance: cfg.maintenance });
});

// Admin: rebuild SHA-256 gamedata manifest(s) on demand
app.post('/api/v1/admin/manifest/rebuild', requireAdmin, async (req, res) => {
  try {
    const reqPlat = String(req.body?.platform || 'all').toLowerCase().trim();
    const targets = reqPlat === 'all' ? VALID_PLATFORMS : [reqPlat];
    for (const t of targets) {
      if (!isValidPlatform(t)) {
        return res.status(400).json({ error: 'invalid_platform', platform: t });
      }
    }

    const cfg = readVersionsConfig();
    const results = {};
    for (const p of targets) {
      const ver = req.body?.gamedataVersion || cfg.platforms?.[p]?.gamedataVersion || undefined;
      const built = await buildPlatformManifest({
        platform: p,
        storageDir: STORAGE_DIR,
        manifestsDir: MANIFESTS_DIR,
        gamedataVersion: ver,
      });
      if (cfg.platforms?.[p]) {
        cfg.platforms[p].gamedataVersion = built.manifest.gamedataVersion;
      }
      results[p] = {
        gamedataVersion: built.manifest.gamedataVersion,
        totalFiles: built.manifest.totalFiles,
        totalBytes: built.manifest.totalBytes,
        etag: built.etag,
      };
    }
    writeVersionsConfig(cfg);
    return res.json({ ok: true, results });
  } catch (err) {
    return res.status(500).json({ error: 'manifest_build_failed', message: err.message });
  }
});

async function rebuildAllManifestsOnStartup() {
  if (String(process.env.AUTO_REBUILD_MANIFESTS || 'true').toLowerCase() === 'false') {
    return;
  }
  console.log('[RL-UpdateAPI] Startup manifest rebuild starting...');
  const cfg = readVersionsConfig();
  for (const p of VALID_PLATFORMS) {
    try {
      const built = await buildPlatformManifest({
        platform: p,
        storageDir: STORAGE_DIR,
        manifestsDir: MANIFESTS_DIR,
      });
      if (cfg.platforms?.[p]) {
        cfg.platforms[p].gamedataVersion = built.manifest.gamedataVersion;
      }
      console.log(
        `[RL-UpdateAPI] Manifest ready: ${p} (${built.manifest.totalFiles} files, ${(
          built.manifest.totalBytes /
          (1024 * 1024)
        ).toFixed(1)} MB)`
      );
    } catch (err) {
      console.error(`[RL-UpdateAPI] Startup manifest rebuild failed for ${p}:`, err.message);
    }
  }
  try {
    writeVersionsConfig(cfg);
  } catch (err) {
    console.error('[RL-UpdateAPI] Failed to save versions.json after startup rebuild:', err.message);
  }
}

if (require.main === module) {
  const server = app.listen(PORT, HOST, () => {
    console.log(`[RL-UpdateAPI] Listening on http://${HOST}:${PORT}`);
    console.log(`[RL-UpdateAPI] Public base URL: ${PUBLIC_BASE_URL}`);
    console.log(`[RL-UpdateAPI] Storage dir:     ${STORAGE_DIR}`);
    rebuildAllManifestsOnStartup();
  });
  // Keep sockets open longer than Dart HttpClient's idleTimeout so pooled
  // Keep-Alive requests never hit "Connection closed before full header was received".
  server.keepAliveTimeout = 65000;
  server.headersTimeout = 66000;
}

module.exports = app;
