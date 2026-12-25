import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

class SampQueryResult {
  final bool online;
  final int players;
  final int maxPlayers;
  final int pingMs;
  final String hostname;
  final String gamemode;

  const SampQueryResult({
    required this.online,
    this.players = 0,
    this.maxPlayers = 500,
    this.pingMs = 0,
    this.hostname = '',
    this.gamemode = '',
  });
}

/// Native Windows PC launcher backend written in pure Dart (`dart:io`).
/// Manages `SAMP/settings.ini`, UDP SA-MP server queries, `gtasa.exe` launch,
/// crash log capture, and local config persistence.
class WindowsPcBackend {
  String dataDir = '';
  String gtasaExePath = '';
  String nickname = 'Player_RL';
  static const String lockedServerHost = '199.119.136.178';
  static const int lockedServerPort = 7777;
  String serverHost = lockedServerHost;
  int serverPort = lockedServerPort;
  static const String defaultApiBaseUrl = 'http://199.119.136.178:15070';
  String apiBaseUrl = defaultApiBaseUrl;
  int fpsLimit = 0;
  String graphicsQuality = 'High';
  bool voiceEnabled = true;

  bool _initialized = false;
  bool get isInitialized => _initialized;

  String get _localAppDataRoot {
    final appData = Platform.environment['LOCALAPPDATA'] ?? Directory.current.path;
    final dir = Directory('$appData\\RealLifeRoleplay');
    if (!dir.existsSync()) dir.createSync(recursive: true);
    return dir.path;
  }

  File get _configFile => File('$_localAppDataRoot\\launcher_pc.json');

  File get _crashLogFile => File('$_localAppDataRoot\\crash.log');

  Future<void> initialize() async {
    if (!Platform.isWindows) return;
    _initialized = true;

    // 1. Load persisted launcher config
    if (_configFile.existsSync()) {
      try {
        final map = jsonDecode(await _configFile.readAsString()) as Map<String, dynamic>;
        nickname = (map['nickname'] as String?) ?? nickname;
        serverHost = lockedServerHost;
        serverPort = lockedServerPort;
        final savedApi = (map['apiBaseUrl'] as String?)?.trim() ?? '';
        if (savedApi.isNotEmpty &&
            savedApi != 'http://127.0.0.1:8080' &&
            savedApi != 'http://localhost:8080') {
          apiBaseUrl = savedApi;
        }
        dataDir = (map['dataDir'] as String?) ?? '';
        gtasaExePath = (map['gtasaExePath'] as String?) ?? '';
        fpsLimit = (map['fpsLimit'] as num?)?.toInt() ?? fpsLimit;
        graphicsQuality = (map['graphicsQuality'] as String?) ?? graphicsQuality;
        voiceEnabled = (map['voiceEnabled'] as bool?) ?? voiceEnabled;
      } catch (_) {}
    }

    // 2. Auto-detect gtasa.exe if not set or moved
    if (gtasaExePath.isEmpty || !File(gtasaExePath).existsSync()) {
      gtasaExePath = _detectGtasaExe();
    }

    // 3. Auto-detect GTASA_DATA folder if not set or moved
    if (dataDir.isEmpty || !Directory(dataDir).existsSync()) {
      dataDir = _detectDataDir();
    }

    // 4. Read SAMP/settings.ini if present in dataDir
    _readSettingsIni();
    await _saveConfig();
  }

  String _detectGtasaExe() {
    final exeDir = File(Platform.resolvedExecutable).parent.path;
    final cwd = Directory.current.path;
    final candidates = <String>[
      '$_localAppDataRoot\\gtasa.exe',
      '$exeDir\\gamedata\\gtasa.exe',
      '$exeDir\\gtasa.exe',
      '$exeDir\\game\\gtasa.exe',
      '$cwd\\gamedata\\gtasa.exe',
      '$cwd\\gtasa.exe',
      '$cwd\\build\\windows-x64\\gtasa.exe',
      '$cwd\\..\\..\\build\\windows-x64\\gtasa.exe',
      '$cwd\\..\\..\\..\\build\\windows-x64\\gtasa.exe',
      'C:\\CL\\SA-MP-Mobile-Launcher\\gtasa-android-matching\\build\\windows-x64\\gtasa.exe',
    ];
    for (final c in candidates) {
      final f = File(c);
      if (f.existsSync()) return f.absolute.path;
    }
    return '$_localAppDataRoot\\gtasa.exe';
  }

  String _detectDataDir() {
    final envData = Platform.environment['GTASA_DATA'];
    if (envData != null && envData.trim().isNotEmpty && Directory(envData).existsSync()) {
      return Directory(envData).absolute.path;
    }
    // Primary standard Windows PC gamedata directory: %LOCALAPPDATA%\ReallifeRp
    return _localAppDataRoot;
  }

  bool get isDataReady {
    if (dataDir.isEmpty) return false;
    final d = Directory(dataDir);
    if (!d.existsSync()) return false;
    return File('${d.path}\\SAMP\\settings.ini').existsSync() ||
        Directory('${d.path}\\models').existsSync() ||
        Directory('${d.path}\\texdb').existsSync();
  }

  void _readSettingsIni() {
    if (dataDir.isEmpty) return;
    final ini = File('$dataDir\\SAMP\\settings.ini');
    if (!ini.existsSync()) return;
    try {
      for (final raw in ini.readAsLinesSync()) {
        final line = raw.trim();
        if (line.isEmpty || line.startsWith('[') || line.startsWith(';') || line.startsWith('#')) {
          continue;
        }
        final eq = line.indexOf('=');
        if (eq <= 0) continue;
        final k = line.substring(0, eq).trim().toLowerCase();
        final v = line.substring(eq + 1).trim();
        if (k == 'name' && v.isNotEmpty) nickname = v;
        if (k == 'fpslimit' || k == 'fps_limit' || k == 'maxfps') {
          final parsed = int.tryParse(v);
          if (parsed != null && parsed >= 0) fpsLimit = parsed;
        }
        serverHost = lockedServerHost;
        serverPort = lockedServerPort;
      }
    } catch (_) {}
  }

  Future<void> writeSettingsIni() async {
    if (dataDir.isEmpty) return;
    final sampDir = Directory('$dataDir\\SAMP');
    if (!sampDir.existsSync()) sampDir.createSync(recursive: true);
    final ini = File('${sampDir.path}\\settings.ini');

    final lines = <String>[];
    bool hasName = false, hasHost = false, hasPort = false, hasOnline = false, hasFps = false;
    if (ini.existsSync()) {
      for (final raw in await ini.readAsLines()) {
        final trimmed = raw.trim();
        final eq = trimmed.indexOf('=');
        if (eq > 0 && !trimmed.startsWith(';') && !trimmed.startsWith('#')) {
          final k = trimmed.substring(0, eq).trim().toLowerCase();
          if (k == 'name') {
            lines.add('name = $nickname');
            hasName = true;
            continue;
          } else if (k == 'host') {
            lines.add('host = $serverHost');
            hasHost = true;
            continue;
          } else if (k == 'port') {
            lines.add('port = $serverPort');
            hasPort = true;
            continue;
          } else if (k == 'online') {
            lines.add('online = 1');
            hasOnline = true;
            continue;
          } else if (k == 'fpslimit' || k == 'fps_limit' || k == 'maxfps') {
            lines.add('fpslimit = $fpsLimit');
            hasFps = true;
            continue;
          }
        }
        lines.add(raw);
      }
    } else {
      lines.add('[client]');
    }
    if (!hasName) lines.add('name = $nickname');
    if (!hasHost) lines.add('host = $serverHost');
    if (!hasPort) lines.add('port = $serverPort');
    if (!hasOnline) lines.add('online = 1');
    if (!hasFps) lines.add('fpslimit = $fpsLimit');
    await ini.writeAsString('${lines.join('\r\n')}\r\n');
  }

  Future<void> _saveConfig() async {
    try {
      await _configFile.writeAsString(jsonEncode({
        'nickname': nickname,
        'serverHost': serverHost,
        'serverPort': serverPort,
        'apiBaseUrl': apiBaseUrl,
        'dataDir': dataDir,
        'gtasaExePath': gtasaExePath,
        'fpsLimit': fpsLimit,
        'graphicsQuality': graphicsQuality,
        'voiceEnabled': voiceEnabled,
      }));
    } catch (_) {}
  }

  Future<void> saveSettings({
    String? nickname,
    String? serverHost,
    int? serverPort,
    String? apiBaseUrl,
    int? fpsLimit,
    String? graphicsQuality,
    bool? voiceEnabled,
  }) async {
    if (nickname != null) this.nickname = nickname;
    this.serverHost = lockedServerHost;
    this.serverPort = lockedServerPort;
    if (apiBaseUrl != null) this.apiBaseUrl = apiBaseUrl;
    if (fpsLimit != null) this.fpsLimit = fpsLimit;
    if (graphicsQuality != null) this.graphicsQuality = graphicsQuality;
    if (voiceEnabled != null) this.voiceEnabled = voiceEnabled;
    await _saveConfig();
    await writeSettingsIni();
  }

  /// Sends a standard SA-MP 0.3.7 UDP info query (`SAMP` + 4-byte IP + 2-byte port + `'i'`).
  Future<SampQueryResult> queryServer(String host, int port) async {
    try {
      final addrs = await InternetAddress.lookup(host, type: InternetAddressType.IPv4)
          .timeout(const Duration(seconds: 2));
      if (addrs.isEmpty) return const SampQueryResult(online: false);
      final ip = addrs.first;
      final ipBytes = ip.rawAddress;
      if (ipBytes.length != 4) return const SampQueryResult(online: false);

      final pkt = Uint8List(11);
      pkt[0] = 0x53; // 'S'
      pkt[1] = 0x41; // 'A'
      pkt[2] = 0x4D; // 'M'
      pkt[3] = 0x50; // 'P'
      pkt[4] = ipBytes[0];
      pkt[5] = ipBytes[1];
      pkt[6] = ipBytes[2];
      pkt[7] = ipBytes[3];
      pkt[8] = port & 0xFF;
      pkt[9] = (port >> 8) & 0xFF;
      pkt[10] = 0x69; // 'i'

      final sock = await RawDatagramSocket.bind(InternetAddress.anyIPv4, 0);
      final sw = Stopwatch()..start();
      final completer = Completer<SampQueryResult>();

      final sub = sock.listen((ev) {
        if (ev == RawSocketEvent.read) {
          final dg = sock.receive();
          if (dg == null || dg.data.length < 16) return;
          sw.stop();
          final data = dg.data;
          if (data[0] != 0x53 || data[1] != 0x41 || data[2] != 0x4D || data[3] != 0x50) return;
          final bd = ByteData.sublistView(data);
          int off = 11;
          off += 1; // password byte
          final players = bd.getUint16(off, Endian.little);
          off += 2;
          final maxPlayers = bd.getUint16(off, Endian.little);
          off += 2;

          String readLenStr() {
            if (off + 4 > data.length) return '';
            final len = bd.getUint32(off, Endian.little);
            off += 4;
            if (off + len > data.length) return '';
            final s = utf8.decode(data.sublist(off, off + len), allowMalformed: true);
            off += len;
            return s;
          }

          final hostname = readLenStr();
          final gamemode = readLenStr();
          if (!completer.isCompleted) {
            completer.complete(SampQueryResult(
              online: true,
              players: players,
              maxPlayers: maxPlayers,
              pingMs: sw.elapsedMilliseconds.clamp(1, 999),
              hostname: hostname,
              gamemode: gamemode,
            ));
          }
        }
      });

      sock.send(pkt, ip, port);
      final res = await completer.future.timeout(
        const Duration(milliseconds: 1800),
        onTimeout: () => const SampQueryResult(online: false),
      );
      await sub.cancel();
      sock.close();
      return res;
    } catch (_) {
      return const SampQueryResult(online: false);
    }
  }

  /// Launches `gtasa.exe` with `GTASA_DATA` and captures crash output if it exits abnormally.
  Future<String?> launchGame({
    required String nickname,
    required String serverHost,
    required int serverPort,
    void Function(String crashLog)? onCrashDetected,
  }) async {
    await saveSettings(nickname: nickname, serverHost: serverHost, serverPort: serverPort);
    if (gtasaExePath.isEmpty || !File(gtasaExePath).existsSync()) {
      gtasaExePath = _detectGtasaExe();
    }
    if (gtasaExePath.isEmpty || !File(gtasaExePath).existsSync()) {
      return 'gtasa.exe not found! Build build/windows-x64/gtasa.exe or place it next to the launcher.';
    }

    final exeFile = File(gtasaExePath);
    final env = Map<String, String>.from(Platform.environment);
    env['GTASA_DATA'] = dataDir;
    final curPath = env['PATH'] ?? '';
    final extraBins = <String>[exeFile.parent.path, 'C:\\msys64\\clang64\\bin'];
    env['PATH'] = '${extraBins.join(';')};$curPath';

    final proc = await Process.start(
      exeFile.path,
      const [],
      workingDirectory: exeFile.parent.path,
      environment: env,
    );

    final logBuf = StringBuffer();
    bool sawCrash = false;
    proc.stdout.transform(utf8.decoder).listen((chunk) {
      if (chunk.contains('CRASH exception=')) sawCrash = true;
      if (logBuf.length < 65536) logBuf.write(chunk);
    });
    proc.stderr.transform(utf8.decoder).listen((chunk) {
      if (chunk.contains('CRASH exception=')) sawCrash = true;
      if (logBuf.length < 65536) logBuf.write(chunk);
    });

    unawaited(proc.exitCode.then((code) async {
      if (code != 0 || sawCrash) {
        final text = 'Exit code: $code\n\n${logBuf.toString()}';
        await _crashLogFile.writeAsString(text);
        onCrashDetected?.call(text);
      }
    }));

    return null;
  }

  Future<String> readCrashLog() async {
    if (!_crashLogFile.existsSync()) return '';
    try {
      return await _crashLogFile.readAsString();
    } catch (_) {
      return '';
    }
  }

  Future<void> clearCrashLog() async {
    if (_crashLogFile.existsSync()) {
      try {
        await _crashLogFile.delete();
      } catch (_) {}
    }
  }

  /// Exports crash log as a `.txt` file and reveals it in Windows Explorer so
  /// the user can drag/attach it directly into Telegram or Discord.
  Future<String?> shareCrashLogAsTxt(String text) async {
    final content = text.trim().isNotEmpty ? text : await readCrashLog();
    if (content.trim().isEmpty) return null;
    try {
      final dir = Directory(_localAppDataRoot);
      if (!dir.existsSync()) dir.createSync(recursive: true);
      final txtFile = File('$_localAppDataRoot\\RealLifeSA-crash-log.txt');
      await txtFile.writeAsString(content);
      await Process.start('explorer.exe', ['/select,${txtFile.path}']);
      return txtFile.path;
    } catch (_) {
      return null;
    }
  }

  Future<void> clearCache() async {
    if (dataDir.isEmpty) return;
    final cacheFile = File('$dataDir\\.rl_manifest_cache.json');
    if (cacheFile.existsSync()) {
      try {
        await cacheFile.delete();
      } catch (_) {}
    }
  }

  Future<void> openUrl(String url) async {
    if (url.trim().isEmpty) return;
    try {
      await Process.start('cmd', ['/c', 'start', '', url], runInShell: true);
    } catch (_) {}
  }

  /// Downloads a direct Windows `.exe` installer to %TEMP% with progress, launches it, and exits.
  /// Falls back to opening the URL in the browser for non-`.exe` links (e.g. GitHub Releases page).
  Future<void> downloadAndInstallUpdate({
    required String url,
    required String version,
    void Function(double progress, String status)? onProgress,
  }) async {
    final trimmed = url.trim();
    if (trimmed.isEmpty) return;

    final lower = trimmed.toLowerCase().split('?').first;
    if (!lower.endsWith('.exe')) {
      onProgress?.call(0.0, 'Opening update page in browser...');
      await openUrl(trimmed);
      return;
    }

    final client = HttpClient()..connectionTimeout = const Duration(seconds: 15);
    try {
      onProgress?.call(0.02, 'Downloading launcher $version...');
      final req = await client.getUrl(Uri.parse(trimmed));
      final res = await req.close();
      if (res.statusCode < 200 || res.statusCode >= 300) {
        throw HttpException('HTTP ${res.statusCode}');
      }

      final tempDir = Directory.systemTemp.path;
      final outPath = '$tempDir\\RealLife-SA-MP-Setup-$version.exe';
      final partFile = File('$outPath.part');
      final sink = partFile.openWrite();
      final total = res.contentLength;
      int received = 0;

      await for (final chunk in res) {
        sink.add(chunk);
        received += chunk.length;
        if (total > 0) {
          final frac = (received / total).clamp(0.0, 1.0);
          final mb = (received / 1048576.0).toStringAsFixed(1);
          final totMb = (total / 1048576.0).toStringAsFixed(1);
          onProgress?.call(0.05 + frac * 0.90, 'Downloading update $version ($mb / $totMb MB)');
        } else {
          final mb = (received / 1048576.0).toStringAsFixed(1);
          onProgress?.call(0.5, 'Downloading update $version ($mb MB)...');
        }
      }
      await sink.flush();
      await sink.close();

      final outFile = File(outPath);
      if (outFile.existsSync()) outFile.deleteSync();
      partFile.renameSync(outPath);

      onProgress?.call(1.0, 'Launching installer $version...');
      await Process.start(outPath, const [], mode: ProcessStartMode.detached);
      exit(0);
    } catch (_) {
      // Fallback to browser if direct download fails
      await openUrl(trimmed);
    } finally {
      client.close(force: true);
    }
  }
}
