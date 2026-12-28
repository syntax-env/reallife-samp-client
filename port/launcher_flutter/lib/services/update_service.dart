import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:flutter/foundation.dart';

class VersionCheckResult {
  final String platform;
  final String latestVersion;
  final String minVersion;
  final bool updateAvailable;
  final bool forceUpdate;
  final String changelog;
  final String downloadUrl;
  final String sha256;
  final String releaseFilename;
  final int releaseBytes;
  final bool maintenance;
  final String maintenanceMessage;
  final String gamedataVersion;
  final String manifestUrl;
  final String serverHost;
  final int serverPort;
  final int totalFiles;
  final int totalBytes;

  const VersionCheckResult({
    required this.platform,
    required this.latestVersion,
    required this.minVersion,
    required this.updateAvailable,
    required this.forceUpdate,
    required this.changelog,
    required this.downloadUrl,
    this.sha256 = '',
    this.releaseFilename = '',
    this.releaseBytes = 0,
    required this.maintenance,
    required this.maintenanceMessage,
    required this.gamedataVersion,
    required this.manifestUrl,
    required this.serverHost,
    required this.serverPort,
    required this.totalFiles,
    required this.totalBytes,
  });

  factory VersionCheckResult.fromJson(Map<String, dynamic> j) {
    return VersionCheckResult(
      platform: (j['platform'] as String?) ?? 'android',
      latestVersion: (j['latestVersion'] as String?) ?? '0.0.0',
      minVersion: (j['minVersion'] as String?) ?? '0.0.0',
      updateAvailable: (j['updateAvailable'] as bool?) ?? false,
      forceUpdate: (j['forceUpdate'] as bool?) ?? false,
      changelog: (j['changelog'] as String?) ?? '',
      downloadUrl: (j['downloadUrl'] as String?) ?? '',
      sha256: (j['sha256'] as String?) ?? '',
      releaseFilename: (j['releaseFilename'] as String?) ?? '',
      releaseBytes: (j['releaseBytes'] as num?)?.toInt() ?? 0,
      maintenance: (j['maintenance'] as bool?) ?? false,
      maintenanceMessage: (j['maintenanceMessage'] as String?) ?? '',
      gamedataVersion: (j['gamedataVersion'] as String?) ?? '',
      manifestUrl: (j['manifestUrl'] as String?) ?? '',
      serverHost: (j['serverHost'] as String?) ?? '',
      serverPort: (j['serverPort'] as num?)?.toInt() ?? 7777,
      totalFiles: (j['totalFiles'] as num?)?.toInt() ?? 0,
      totalBytes: (j['totalBytes'] as num?)?.toInt() ?? 0,
    );
  }
}

/// Cross-platform Auto-Update & Gamedata Diff Sync Service (Windows, Android, iOS).
/// Uses pure Dart `dart:io` + embedded SHA-256 (zero native plugin dependencies).
class UpdateService {
  static String detectPlatform() {
    if (kIsWeb) return 'windows';
    if (Platform.isWindows) return 'windows';
    if (Platform.isIOS) return 'ios';
    return 'android';
  }

  static Future<VersionCheckResult> checkVersion({
    required String apiBaseUrl,
    required String currentVersion,
    String? platformOverride,
  }) async {
    final plat = (platformOverride != null && platformOverride.isNotEmpty)
        ? platformOverride.toLowerCase()
        : detectPlatform();
    final base = apiBaseUrl.replaceAll(RegExp(r'/+$'), '');
    final uri = Uri.parse(
      '$base/api/v1/version?platform=${Uri.encodeQueryComponent(plat)}'
      '&currentVersion=${Uri.encodeQueryComponent(currentVersion)}',
    );

    final client = HttpClient()..connectionTimeout = const Duration(seconds: 10);
    try {
      final req = await client.getUrl(uri);
      final res = await req.close();
      final body = await res.transform(utf8.decoder).join();
      if (res.statusCode < 200 || res.statusCode >= 300) {
        throw HttpException('Version API returned HTTP ${res.statusCode}');
      }
      final map = jsonDecode(body) as Map<String, dynamic>;
      return VersionCheckResult.fromJson(map);
    } finally {
      client.close(force: true);
    }
  }

  static Future<void> syncGamedata({
    required String apiBaseUrl,
    required String dataDir,
    String? platformOverride,
    void Function(double progress, String status)? onProgress,
  }) async {
    final plat = (platformOverride != null && platformOverride.isNotEmpty)
        ? platformOverride.toLowerCase()
        : detectPlatform();
    final base = apiBaseUrl.replaceAll(RegExp(r'/+$'), '');
    final manifestUri = Uri.parse('$base/api/v1/manifest/$plat');

    onProgress?.call(0.02, 'Fetching gamedata manifest...');
    final client = HttpClient()
      ..connectionTimeout = const Duration(seconds: 15)
      ..idleTimeout = const Duration(seconds: 4);

    try {
      final req = await client.getUrl(manifestUri);
      final res = await req.close();
      final body = await res.transform(utf8.decoder).join();
      if (res.statusCode < 200 || res.statusCode >= 300) {
        throw HttpException('Manifest API returned HTTP ${res.statusCode}');
      }
      final manifest = jsonDecode(body) as Map<String, dynamic>;
      final rawFiles = (manifest['files'] as List<dynamic>?) ?? const [];

      final rootDir = Directory(dataDir);
      if (!rootDir.existsSync()) {
        rootDir.createSync(recursive: true);
      }

      // Load local verified hash cache so repeat launches verify in milliseconds
      final cacheFile = File('${rootDir.path}${Platform.pathSeparator}.rl_manifest_cache.json');
      final Map<String, dynamic> hashCache = {};
      if (cacheFile.existsSync()) {
        try {
          final parsed = jsonDecode(await cacheFile.readAsString());
          if (parsed is Map<String, dynamic>) hashCache.addAll(parsed);
        } catch (_) {}
      }

      final toDownload = <Map<String, dynamic>>[];
      final toHash = <Map<String, dynamic>>[];
      int totalDownloadBytes = 0;
      int checkedCount = 0;
      final totalManifestFiles = rawFiles.length;
      int lastCheckEmitMs = 0;

      void emitCheckProgress({bool force = false}) {
        final now = DateTime.now().millisecondsSinceEpoch;
        if (!force && (now - lastCheckEmitMs) < 120) return;
        lastCheckEmitMs = now;
        final frac = totalManifestFiles > 0
            ? (checkedCount / totalManifestFiles).clamp(0.0, 1.0)
            : 1.0;
        onProgress?.call(
          0.06 + frac * 0.19,
          'Verifying $checkedCount / $totalManifestFiles files...',
        );
      }

      onProgress?.call(0.06, 'Scanning $totalManifestFiles game files...');
      for (final item in rawFiles) {
        final f = item as Map<String, dynamic>;
        final relPath = (f['path'] as String).replaceAll('\\', '/');
        final expectedSize = (f['size'] as num).toInt();
        final expectedSha = (f['sha256'] as String).toLowerCase();
        final localPath = '${rootDir.path}${Platform.pathSeparator}${relPath.replaceAll('/', Platform.pathSeparator)}';
        final localFile = File(localPath);

        if (localFile.existsSync()) {
          final st = localFile.statSync();
          if (st.size == expectedSize) {
            final cached = hashCache[relPath];
            if (cached is Map &&
                cached['size'] == st.size &&
                cached['mtime'] == st.modified.millisecondsSinceEpoch &&
                cached['sha256'] == expectedSha) {
              checkedCount++;
              continue;
            }
            toHash.add({
              'file': f,
              'relPath': relPath,
              'localPath': localPath,
              'expectedSha': expectedSha,
              'size': st.size,
              'mtime': st.modified.millisecondsSinceEpoch,
            });
            continue;
          }
        }
        toDownload.add(f);
        totalDownloadBytes += expectedSize;
        checkedCount++;
      }

      emitCheckProgress(force: true);

      // Verify uncached existing files in parallel background isolates so the UI never freezes.
      if (toHash.isNotEmpty) {
        final batches = <List<Map<String, dynamic>>>[];
        var curBatch = <Map<String, dynamic>>[];
        int curBatchBytes = 0;
        for (final entry in toHash) {
          curBatch.add(entry);
          curBatchBytes += (entry['size'] as int);
          if (curBatch.length >= 64 || curBatchBytes >= 32 * 1024 * 1024) {
            batches.add(curBatch);
            curBatch = <Map<String, dynamic>>[];
            curBatchBytes = 0;
          }
        }
        if (curBatch.isNotEmpty) batches.add(curBatch);

        int nextBatch = 0;
        int hashedSinceSave = 0;
        final hashWorkers = batches.length < 4 ? batches.length : 4;

        Future<void> hashWorker() async {
          while (true) {
            final bIdx = nextBatch++;
            if (bIdx >= batches.length) break;
            final batch = batches[bIdx];
            final paths = batch.map((e) => e['localPath'] as String).toList(growable: false);
            final hashes = await compute(_sha256BatchSync, paths);
            for (int i = 0; i < batch.length; i++) {
              final entry = batch[i];
              final actualSha = hashes[i];
              if (actualSha == entry['expectedSha']) {
                hashCache[entry['relPath'] as String] = {
                  'size': entry['size'],
                  'mtime': entry['mtime'],
                  'sha256': actualSha,
                };
              } else {
                final f = entry['file'] as Map<String, dynamic>;
                toDownload.add(f);
                totalDownloadBytes += (f['size'] as num).toInt();
              }
              checkedCount++;
              hashedSinceSave++;
            }
            emitCheckProgress();
            if (hashedSinceSave >= 400) {
              hashedSinceSave = 0;
              try {
                await cacheFile.writeAsString(jsonEncode(hashCache));
              } catch (_) {}
            }
          }
        }

        await Future.wait(List.generate(hashWorkers, (_) => hashWorker()));
        emitCheckProgress(force: true);
      }

      if (toDownload.isEmpty) {
        await cacheFile.writeAsString(jsonEncode(hashCache));
        onProgress?.call(1.0, 'All $totalManifestFiles game files verified!');
        return;
      }

      int downloadedBytes = 0;
      int completedFiles = 0;
      final totalFiles = toDownload.length;
      int lastEmitMs = 0;
      int nextIndex = 0;
      Object? firstError;

      void emitProgress({bool force = false}) {
        final now = DateTime.now().millisecondsSinceEpoch;
        if (!force && (now - lastEmitMs) < 120) return;
        lastEmitMs = now;
        final frac = totalDownloadBytes > 0
            ? (downloadedBytes / totalDownloadBytes).clamp(0.0, 1.0)
            : (completedFiles / totalFiles);
        final dlMb = (downloadedBytes / 1048576.0).toStringAsFixed(1);
        final totMb = (totalDownloadBytes / 1048576.0).toStringAsFixed(1);
        onProgress?.call(
          0.25 + frac * 0.73,
          'Downloading $completedFiles/$totalFiles ($dlMb / $totMb MB)',
        );
      }

      client.maxConnectionsPerHost = 6;
      const int maxWorkers = 6;
      final workerCount = totalFiles < maxWorkers ? totalFiles : maxWorkers;

      Future<void> worker() async {
        while (firstError == null) {
          final idx = nextIndex++;
          if (idx >= totalFiles) break;
          final f = toDownload[idx];
          try {
            final relPath = (f['path'] as String).replaceAll('\\', '/');
            final expectedSize = (f['size'] as num).toInt();
            final expectedSha = (f['sha256'] as String).toLowerCase();
            final rawUrl = (f['url'] as String?) ?? '/api/v1/files/$plat/$relPath';
            final fileUri = Uri.parse(rawUrl.startsWith('http') ? rawUrl : '$base$rawUrl');

            final destFile = File('${rootDir.path}${Platform.pathSeparator}${relPath.replaceAll('/', Platform.pathSeparator)}');
            if (!destFile.parent.existsSync()) {
              destFile.parent.createSync(recursive: true);
            }
            final partFile = File('${destFile.path}.part');
            const int maxAttempts = 5;
            String actualSha = '';
            Object? lastErr;

            for (int attempt = 1; attempt <= maxAttempts; attempt++) {
              int existing = 0;
              int attemptWritten = 0;
              try {
                if (partFile.existsSync()) {
                  final st = partFile.statSync();
                  if (st.size > 0 && st.size < expectedSize) {
                    existing = st.size;
                  } else if (st.size > expectedSize) {
                    partFile.deleteSync();
                  }
                }
                if (attempt == 1 && existing > 0) {
                  downloadedBytes += existing;
                }

                final fReq = await client.getUrl(fileUri);
                if (attempt > 1) {
                  // Force a fresh TCP connection on retry to avoid stale pooled sockets.
                  fReq.persistentConnection = false;
                }
                if (existing > 0) {
                  fReq.headers.set(HttpHeaders.rangeHeader, 'bytes=$existing-');
                }
                final fRes = await fReq.close();
                if (fRes.statusCode != 200 && fRes.statusCode != 206) {
                  await fRes.drain<void>();
                  throw HttpException('HTTP ${fRes.statusCode} downloading $relPath');
                }

                final appendMode = (fRes.statusCode == 206 && existing > 0);
                if (!appendMode && existing > 0) {
                  downloadedBytes = (downloadedBytes - existing).clamp(0, totalDownloadBytes);
                }
                final sink = partFile.openWrite(
                  mode: appendMode ? FileMode.append : FileMode.write,
                );
                try {
                  await for (final chunk in fRes) {
                    sink.add(chunk);
                    attemptWritten += chunk.length;
                    downloadedBytes += chunk.length;
                    emitProgress();
                  }
                  await sink.flush();
                } finally {
                  await sink.close();
                }

                actualSha = expectedSize >= 1024 * 1024
                    ? await compute(_sha256FileSync, partFile.path)
                    : await sha256File(partFile);
                if (actualSha != expectedSha) {
                  try {
                    partFile.deleteSync();
                  } catch (_) {}
                  downloadedBytes =
                      (downloadedBytes - existing - attemptWritten).clamp(0, totalDownloadBytes);
                  throw StateError('SHA-256 verification failed for $relPath');
                }
                lastErr = null;
                break;
              } catch (e) {
                lastErr = e;
                if (attempt >= maxAttempts) break;
                await Future<void>.delayed(Duration(milliseconds: 250 * attempt));
              }
            }

            if (lastErr != null) {
              throw lastErr;
            }

            if (destFile.existsSync()) destFile.deleteSync();
            partFile.renameSync(destFile.path);
            final st = destFile.statSync();
            hashCache[relPath] = {
              'size': st.size,
              'mtime': st.modified.millisecondsSinceEpoch,
              'sha256': actualSha,
            };
            completedFiles++;
            emitProgress();
            if (completedFiles % 200 == 0) {
              try {
                await cacheFile.writeAsString(jsonEncode(hashCache));
              } catch (_) {}
            }
          } catch (e) {
            firstError ??= e;
            break;
          }
        }
      }

      emitProgress(force: true);
      await Future.wait(List.generate(workerCount, (_) => worker()));
      await cacheFile.writeAsString(jsonEncode(hashCache));
      if (firstError != null) {
        throw firstError!;
      }

      onProgress?.call(1.0, 'Updated $completedFiles file(s) successfully!');
    } finally {
      client.close(force: true);
    }
  }

  /// Downloads a self-hosted release installer (APK / IPA / EXE) directly inside
  /// the launcher with live progress and optional SHA-256 verification.
  static Future<File> downloadReleaseFile({
    required String url,
    required String destPath,
    String expectedSha256 = '',
    String label = 'update',
    void Function(double progress, String status)? onProgress,
  }) async {
    final destFile = File(destPath);
    if (!destFile.parent.existsSync()) {
      destFile.parent.createSync(recursive: true);
    }
    final partFile = File('$destPath.part');
    if (partFile.existsSync()) {
      try {
        partFile.deleteSync();
      } catch (_) {}
    }

    final client = HttpClient()..connectionTimeout = const Duration(seconds: 15);
    try {
      onProgress?.call(0.02, 'Downloading $label...');
      final req = await client.getUrl(Uri.parse(url));
      final res = await req.close();
      if (res.statusCode < 200 || res.statusCode >= 300) {
        throw HttpException('HTTP ${res.statusCode} downloading $label');
      }

      final total = res.contentLength;
      int received = 0;
      int lastEmitMs = 0;
      final sink = partFile.openWrite();

      await for (final chunk in res) {
        sink.add(chunk);
        received += chunk.length;
        final now = DateTime.now().millisecondsSinceEpoch;
        if ((now - lastEmitMs) >= 120) {
          lastEmitMs = now;
          if (total > 0) {
            final frac = (received / total).clamp(0.0, 1.0);
            final mb = (received / 1048576.0).toStringAsFixed(1);
            final totMb = (total / 1048576.0).toStringAsFixed(1);
            onProgress?.call(
              0.04 + frac * 0.88,
              'Downloading $label ($mb / $totMb MB)',
            );
          } else {
            final mb = (received / 1048576.0).toStringAsFixed(1);
            onProgress?.call(0.5, 'Downloading $label ($mb MB)...');
          }
        }
      }
      await sink.flush();
      await sink.close();

      final wantSha = expectedSha256.trim().toLowerCase();
      if (wantSha.isNotEmpty) {
        onProgress?.call(0.95, 'Verifying $label checksum...');
        final actualSha = await compute(_sha256FileSync, partFile.path);
        if (actualSha != wantSha) {
          try {
            partFile.deleteSync();
          } catch (_) {}
          throw StateError('SHA-256 verification failed for $label');
        }
      }

      if (destFile.existsSync()) destFile.deleteSync();
      partFile.renameSync(destFile.path);
      onProgress?.call(1.0, 'Downloaded $label!');
      return destFile;
    } finally {
      client.close(force: true);
    }
  }

  /// Pure-Dart streaming SHA-256 (FIPS 180-4) so zero extra packages are needed.
  static Future<String> sha256File(File file) async {
    final hasher = _Sha256();
    await for (final chunk in file.openRead()) {
      hasher.add(chunk);
    }
    return hasher.closeHex();
  }

  /// Pure-Dart SHA-256 of a UTF-8 string (returns lowercase 64-char hex).
  static String sha256String(String input) {
    final hasher = _Sha256();
    hasher.add(utf8.encode(input));
    return hasher.closeHex();
  }
}

/// Fast synchronous SHA-256 executed inside background `Isolate.run` workers.
String _sha256FileSync(String path) {
  final raf = File(path).openSync();
  try {
    final hasher = _Sha256();
    final buf = Uint8List(512 * 1024);
    while (true) {
      final n = raf.readIntoSync(buf);
      if (n <= 0) break;
      hasher.addRange(buf, n);
    }
    return hasher.closeHex();
  } finally {
    raf.closeSync();
  }
}

List<String> _sha256BatchSync(List<String> paths) {
  final out = List<String>.filled(paths.length, '', growable: false);
  for (int i = 0; i < paths.length; i++) {
    try {
      out[i] = _sha256FileSync(paths[i]);
    } catch (_) {
      out[i] = '';
    }
  }
  return out;
}

class _Sha256 {
  static const List<int> _k = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
  ];

  final Uint32List _h = Uint32List.fromList([
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
  ]);
  final Uint8List _buf = Uint8List(64);
  final Uint32List _w = Uint32List(64);
  int _bufLen = 0;
  int _totalBytes = 0;

  void add(List<int> data) => addRange(data, data.length);

  void addRange(List<int> data, int len) {
    int offset = 0;
    _totalBytes += len;
    while (offset < len) {
      final take = (64 - _bufLen) < (len - offset) ? (64 - _bufLen) : (len - offset);
      for (int i = 0; i < take; i++) {
        _buf[_bufLen + i] = data[offset + i];
      }
      _bufLen += take;
      offset += take;
      if (_bufLen == 64) {
        _processBlock();
        _bufLen = 0;
      }
    }
  }

  String closeHex() {
    final totalBits = _totalBytes * 8;
    _buf[_bufLen++] = 0x80;
    if (_bufLen > 56) {
      while (_bufLen < 64) {
        _buf[_bufLen++] = 0;
      }
      _processBlock();
      _bufLen = 0;
    }
    while (_bufLen < 56) {
      _buf[_bufLen++] = 0;
    }
    final highBits = (totalBits ~/ 0x100000000) & 0xffffffff;
    final lowBits = totalBits & 0xffffffff;
    for (int i = 0; i < 4; i++) {
      _buf[56 + i] = (highBits >> (24 - i * 8)) & 0xff;
      _buf[60 + i] = (lowBits >> (24 - i * 8)) & 0xff;
    }
    _processBlock();

    final sb = StringBuffer();
    for (int i = 0; i < 8; i++) {
      sb.write(_h[i].toRadixString(16).padLeft(8, '0'));
    }
    return sb.toString();
  }

  static int _rotr(int x, int n) => ((x >>> n) | (x << (32 - n))) & 0xffffffff;

  void _processBlock() {
    for (int i = 0; i < 16; i++) {
      _w[i] = ((_buf[i * 4] << 24) |
              (_buf[i * 4 + 1] << 16) |
              (_buf[i * 4 + 2] << 8) |
              _buf[i * 4 + 3]) &
          0xffffffff;
    }
    for (int i = 16; i < 64; i++) {
      final s0 = _rotr(_w[i - 15], 7) ^ _rotr(_w[i - 15], 18) ^ (_w[i - 15] >>> 3);
      final s1 = _rotr(_w[i - 2], 17) ^ _rotr(_w[i - 2], 19) ^ (_w[i - 2] >>> 10);
      _w[i] = (_w[i - 16] + s0 + _w[i - 7] + s1) & 0xffffffff;
    }
    int a = _h[0], b = _h[1], c = _h[2], d = _h[3];
    int e = _h[4], f = _h[5], g = _h[6], h = _h[7];

    for (int i = 0; i < 64; i++) {
      final s1 = _rotr(e, 6) ^ _rotr(e, 11) ^ _rotr(e, 25);
      final ch = (e & f) ^ ((~e & 0xffffffff) & g);
      final temp1 = (h + s1 + ch + _k[i] + _w[i]) & 0xffffffff;
      final s0 = _rotr(a, 2) ^ _rotr(a, 13) ^ _rotr(a, 22);
      final maj = (a & b) ^ (a & c) ^ (b & c);
      final temp2 = (s0 + maj) & 0xffffffff;

      h = g;
      g = f;
      f = e;
      e = (d + temp1) & 0xffffffff;
      d = c;
      c = b;
      b = a;
      a = (temp1 + temp2) & 0xffffffff;
    }

    _h[0] = (_h[0] + a) & 0xffffffff;
    _h[1] = (_h[1] + b) & 0xffffffff;
    _h[2] = (_h[2] + c) & 0xffffffff;
    _h[3] = (_h[3] + d) & 0xffffffff;
    _h[4] = (_h[4] + e) & 0xffffffff;
    _h[5] = (_h[5] + f) & 0xffffffff;
    _h[6] = (_h[6] + g) & 0xffffffff;
    _h[7] = (_h[7] + h) & 0xffffffff;
  }
}
