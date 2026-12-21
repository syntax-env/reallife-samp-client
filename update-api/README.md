# Real Life Roleplay — Cross-Platform Auto-Update & Version Controller API

Self-hosted Node.js (Express) API for **Windows, Android, and iOS** that manages:
- **Version Control**: `latestVersion` (optional update banner), `minVersion` (force-update lock), `changelog`, `downloadUrl`, and global `maintenance` mode.
- **Per-Platform Gamedata Diff Manifests**: Layers `storage/common/` + `storage/mobile/` (shared by Android & iOS) + `storage/<platform>/` (so shared assets aren't duplicated, while platform-specific files override cleanly) with SHA-256 integrity checks.
- **Resumable File Downloads**: Full HTTP `Range` (`206 Partial Content`) + `ETag` support so mobile & PC launchers resume interrupted downloads without restarting.

## Quick Start

```bash
cd update-api
cp .env.example .env
# Edit .env and set a strong ADMIN_TOKEN + your PUBLIC_BASE_URL
npm install
```

1. Place shared game data in `storage/common/`, shared Android+iOS mobile game data in `storage/mobile/`, and any single-platform overrides in `storage/windows/`, `storage/android/`, or `storage/ios/`.
2. Generate SHA-256 manifests:
   ```bash
   npm run manifest
   # Or from an existing folder:
   node scripts/build-manifest.js --platform windows --src "C:/path/to/gamedata" --version 2026.12.21.1
   ```
3. Start the server:
   ```bash
   npm start
   ```

## API Endpoints

| Method | Path | Description |
|---|---|---|
| `GET` | `/api/v1/health` | Health status & manifest summary for all platforms |
| `GET` | `/api/v1/version?platform=windows\|android\|ios&currentVersion=2.6.0` | Returns `updateAvailable`, `forceUpdate`, `maintenance`, `manifestUrl`, `changelog`, `downloadUrl`, `serverHost`, `serverPort` |
| `GET` | `/api/v1/manifest/:platform` | Returns SHA-256 file list for the platform (`ETag` / `304 Not Modified` supported) |
| `GET` | `/api/v1/files/:platform/*` | Streams file with HTTP `Range` (`206 Partial Content`) resume support |
| `PUT` | `/api/v1/admin/version/:platform` | *(Bearer `ADMIN_TOKEN`)* Live-update `latestVersion`, `minVersion`, `changelog`, `downloadUrl`, `maintenance` |
| `POST` | `/api/v1/admin/manifest/rebuild` | *(Bearer `ADMIN_TOKEN`)* Rebuild manifest(s) on demand (`{"platform":"all"}`) |
