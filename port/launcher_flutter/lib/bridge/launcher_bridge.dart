import 'dart:async';
import 'dart:io';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import '../services/update_service.dart';
import '../services/windows_pc_backend.dart';

class LauncherState {
  final String platform;
  final String nickname;
  final String serverHost;
  final int serverPort;
  final String serverName;
  final String gamemode;
  final int onlinePlayers;
  final int maxPlayers;
  final int pingMs;
  final bool serverOnline;
  final bool dataReady;
  final bool isSyncing;
  final bool isLaunching;
  final double syncProgress;
  final String syncStatus;
  final String appVersion;
  final bool updateAvailable;
  final bool forceUpdate;
  final String updateVersion;
  final String updateChangelog;
  final String updateUrl;
  final String updateSha256;
  final bool maintenance;
  final String maintenanceMessage;
  final String apiBaseUrl;
  final String dataDir;
  final String gamedataVersion;
  final int fpsLimit;
  final String graphicsQuality;
  final bool voiceEnabled;
  final bool micPermissionGranted;
  final bool hasCrashLog;
  final String crashLog;

  const LauncherState({
    this.platform = 'mobile',
    this.nickname = '',
    this.serverHost = LauncherBridge.lockedServerHost,
    this.serverPort = LauncherBridge.lockedServerPort,
    this.serverName = 'Real Life Roleplay',
    this.gamemode = 'RL-RP v2.6',
    this.onlinePlayers = 0,
    this.maxPlayers = 500,
    this.pingMs = 0,
    this.serverOnline = false,
    this.dataReady = false,
    this.isSyncing = false,
    this.isLaunching = false,
    this.syncProgress = 0.0,
    this.syncStatus = 'Ready to play',
    this.appVersion = '1.0.13',
    this.updateAvailable = false,
    this.forceUpdate = false,
    this.updateVersion = '',
    this.updateChangelog = '',
    this.updateUrl = '',
    this.updateSha256 = '',
    this.maintenance = false,
    this.maintenanceMessage = '',
    this.apiBaseUrl = 'http://199.119.136.178:15070',
    this.dataDir = '',
    this.gamedataVersion = '',
    this.fpsLimit = 0,
    this.graphicsQuality = 'High',
    this.voiceEnabled = true,
    this.micPermissionGranted = true,
    this.hasCrashLog = false,
    this.crashLog = '',
  });

  LauncherState copyWith({
    String? platform,
    String? nickname,
    String? serverHost,
    int? serverPort,
    String? serverName,
    String? gamemode,
    int? onlinePlayers,
    int? maxPlayers,
    int? pingMs,
    bool? serverOnline,
    bool? dataReady,
    bool? isSyncing,
    bool? isLaunching,
    double? syncProgress,
    String? syncStatus,
    String? appVersion,
    bool? updateAvailable,
    bool? forceUpdate,
    String? updateVersion,
    String? updateChangelog,
    String? updateUrl,
    String? updateSha256,
    bool? maintenance,
    String? maintenanceMessage,
    String? apiBaseUrl,
    String? dataDir,
    String? gamedataVersion,
    int? fpsLimit,
    String? graphicsQuality,
    bool? voiceEnabled,
    bool? micPermissionGranted,
    bool? hasCrashLog,
    String? crashLog,
  }) {
    return LauncherState(
      platform: platform ?? this.platform,
      nickname: nickname ?? this.nickname,
      serverHost: serverHost ?? this.serverHost,
      serverPort: serverPort ?? this.serverPort,
      serverName: serverName ?? this.serverName,
      gamemode: gamemode ?? this.gamemode,
      onlinePlayers: onlinePlayers ?? this.onlinePlayers,
      maxPlayers: maxPlayers ?? this.maxPlayers,
      pingMs: pingMs ?? this.pingMs,
      serverOnline: serverOnline ?? this.serverOnline,
      dataReady: dataReady ?? this.dataReady,
      isSyncing: isSyncing ?? this.isSyncing,
      isLaunching: isLaunching ?? this.isLaunching,
      syncProgress: syncProgress ?? this.syncProgress,
      syncStatus: syncStatus ?? this.syncStatus,
      appVersion: appVersion ?? this.appVersion,
      updateAvailable: updateAvailable ?? this.updateAvailable,
      forceUpdate: forceUpdate ?? this.forceUpdate,
      updateVersion: updateVersion ?? this.updateVersion,
      updateChangelog: updateChangelog ?? this.updateChangelog,
      updateUrl: updateUrl ?? this.updateUrl,
      updateSha256: updateSha256 ?? this.updateSha256,
      maintenance: maintenance ?? this.maintenance,
      maintenanceMessage: maintenanceMessage ?? this.maintenanceMessage,
      apiBaseUrl: apiBaseUrl ?? this.apiBaseUrl,
      dataDir: dataDir ?? this.dataDir,
      gamedataVersion: gamedataVersion ?? this.gamedataVersion,
      fpsLimit: fpsLimit ?? this.fpsLimit,
      graphicsQuality: graphicsQuality ?? this.graphicsQuality,
      voiceEnabled: voiceEnabled ?? this.voiceEnabled,
      micPermissionGranted: micPermissionGranted ?? this.micPermissionGranted,
      hasCrashLog: hasCrashLog ?? this.hasCrashLog,
      crashLog: crashLog ?? this.crashLog,
    );
  }

  LauncherState mergeMap(Map<dynamic, dynamic> map) {
    return copyWith(
      platform: map['platform'] as String?,
      nickname: map['nickname'] as String?,
      serverHost: LauncherBridge.lockedServerHost,
      serverPort: LauncherBridge.lockedServerPort,
      serverName: map['serverName'] as String?,
      gamemode: map['gamemode'] as String?,
      onlinePlayers: (map['onlinePlayers'] as num?)?.toInt(),
      maxPlayers: (map['maxPlayers'] as num?)?.toInt(),
      pingMs: (map['pingMs'] as num?)?.toInt(),
      serverOnline: map['serverOnline'] as bool?,
      dataReady: map['dataReady'] as bool?,
      isSyncing: map['isSyncing'] as bool?,
      isLaunching: map['isLaunching'] as bool?,
      syncProgress: (map['syncProgress'] as num?)?.toDouble(),
      syncStatus: map['syncStatus'] as String?,
      appVersion: map['appVersion'] as String?,
      updateAvailable: map['updateAvailable'] as bool?,
      forceUpdate: map['forceUpdate'] as bool?,
      updateVersion: map['updateVersion'] as String?,
      updateChangelog: map['updateChangelog'] as String?,
      updateUrl: map['updateUrl'] as String?,
      updateSha256: map['updateSha256'] as String?,
      maintenance: map['maintenance'] as bool?,
      maintenanceMessage: map['maintenanceMessage'] as String?,
      apiBaseUrl: map['apiBaseUrl'] as String?,
      dataDir: map['dataDir'] as String?,
      gamedataVersion: map['gamedataVersion'] as String?,
      fpsLimit: (map['fpsLimit'] as num?)?.toInt(),
      graphicsQuality: map['graphicsQuality'] as String?,
      voiceEnabled: map['voiceEnabled'] as bool?,
      micPermissionGranted: map['micPermissionGranted'] as bool?,
      hasCrashLog: map['hasCrashLog'] as bool?,
      crashLog: map['crashLog'] as String?,
    );
  }
}

/// Cross-platform MethodChannel bridge shared by Android (`MainActivity`) and iOS (`SampIOSLauncherUI`).
class LauncherBridge {
  LauncherBridge._() {
    _channel.setMethodCallHandler(_handleNativeCall);
  }

  static final LauncherBridge instance = LauncherBridge._();
  static const MethodChannel _channel = MethodChannel('reallife.launcher/bridge');
  static const String lockedServerHost = '199.119.136.178';
  static const int lockedServerPort = 7776;
  // Shared with open.mp launcher_auth.inc (RL_LAUNCHER_SECRET)
  static const String _launcherAuthSecret = 'RL26_Lnch#9f4A2c8E1b7D0xQ5mW3vK8';

  final ValueNotifier<LauncherState> state = ValueNotifier<LauncherState>(
    const LauncherState(),
  );

  bool _attachedToNative = false;
  bool get isAttachedToNative => _attachedToNative;

  final WindowsPcBackend _winBackend = WindowsPcBackend();
  bool get _isWindowsStandalone => !kIsWeb && !_attachedToNative && Platform.isWindows;

  Future<void>? _initFuture;
  Future<void> get ready => _initFuture ?? initialize();

  Future<void> initialize() {
    return _initFuture ??= _doInitialize();
  }

  Future<void> _doInitialize() async {
    try {
      final res = await _channel.invokeMapMethod<dynamic, dynamic>('getInitialState');
      if (res != null) {
        _attachedToNative = true;
        state.value = state.value.mergeMap(res);
        // Automatically prompt for microphone permission on boot only if not granted yet
        if (!state.value.micPermissionGranted) {
          unawaited(requestMicPermission());
        }
      }
    } on MissingPluginException {
      _attachedToNative = false;
      if (!kIsWeb && Platform.isWindows) {
        await _winBackend.initialize();
        final crashLog = await _winBackend.readCrashLog();
        state.value = state.value.copyWith(
          platform: 'Windows PC',
          nickname: _winBackend.nickname,
          serverHost: _winBackend.serverHost,
          serverPort: _winBackend.serverPort,
          apiBaseUrl: _winBackend.apiBaseUrl,
          dataDir: _winBackend.dataDir,
          fpsLimit: _winBackend.fpsLimit,
          graphicsQuality: _winBackend.graphicsQuality,
          voiceEnabled: _winBackend.voiceEnabled,
          dataReady: _winBackend.isDataReady,
          syncProgress: _winBackend.isDataReady ? 1.0 : 0.0,
          syncStatus: _winBackend.isDataReady
              ? 'Game data ready (${_winBackend.dataDir})'
              : 'Click Sync to download Windows game data',
          hasCrashLog: crashLog.trim().isNotEmpty,
          crashLog: crashLog,
        );
        unawaited(queryServerStatus());
      } else {
        // Standalone preview mode (e.g. Flutter Web/Emulator preview)
        state.value = state.value.copyWith(
          platform: kIsWeb ? 'Web Preview' : defaultTargetPlatform.name,
          nickname: 'Player_RL',
          serverOnline: true,
          onlinePlayers: 142,
          maxPlayers: 500,
          pingMs: 24,
          dataReady: true,
          syncProgress: 1.0,
          syncStatus: 'Game data verified (Preview)',
        );
      }
    } catch (_) {}
    unawaited(checkForUpdates());
    final st = state.value;
    if (st.dataDir.trim().isNotEmpty && st.apiBaseUrl.trim().isNotEmpty) {
      unawaited(syncGameData());
    }
  }

  Future<void> checkForUpdates() async {
    final st = state.value;
    if (st.apiBaseUrl.trim().isEmpty) return;
    try {
      final res = await UpdateService.checkVersion(
        apiBaseUrl: st.apiBaseUrl,
        currentVersion: st.appVersion,
      );
      state.value = state.value.copyWith(
        updateAvailable: res.updateAvailable,
        forceUpdate: res.forceUpdate,
        updateVersion: res.latestVersion,
        updateChangelog: res.changelog,
        updateUrl: res.downloadUrl,
        updateSha256: res.sha256,
        maintenance: res.maintenance,
        maintenanceMessage: res.maintenanceMessage,
        gamedataVersion: res.gamedataVersion,
      );
    } catch (_) {
      // Offline / unreachable update server: do not block local play
    }
  }

  Future<dynamic> _handleNativeCall(MethodCall call) async {
    final args = call.arguments;
    if (args is Map) {
      switch (call.method) {
        case 'onStateUpdate':
        case 'onSyncProgress':
        case 'onServerQuery':
          state.value = state.value.mergeMap(args);
          break;
      }
    }
    return null;
  }

  Future<void> saveNickname(String nickname) async {
    state.value = state.value.copyWith(nickname: nickname);
    if (_isWindowsStandalone) {
      await _winBackend.saveSettings(nickname: nickname);
      return;
    }
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('saveNickname', {'nickname': nickname});
    } catch (_) {}
  }

  Future<void> saveSettings({
    String? serverHost,
    int? serverPort,
    int? fpsLimit,
    String? graphicsQuality,
    bool? voiceEnabled,
  }) async {
    state.value = state.value.copyWith(
      serverHost: lockedServerHost,
      serverPort: lockedServerPort,
      fpsLimit: fpsLimit,
      graphicsQuality: graphicsQuality,
      voiceEnabled: voiceEnabled,
    );
    if (_isWindowsStandalone) {
      await _winBackend.saveSettings(
        fpsLimit: fpsLimit,
        graphicsQuality: graphicsQuality,
        voiceEnabled: voiceEnabled,
      );
      return;
    }
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('saveSettings', {
        'serverHost': lockedServerHost,
        'serverPort': lockedServerPort,
        'fpsLimit': state.value.fpsLimit,
        'graphicsQuality': state.value.graphicsQuality,
        'voiceEnabled': state.value.voiceEnabled,
      });
    } catch (_) {}
  }

  void dismissLaunchOverlay() {
    if (state.value.isLaunching) {
      state.value = state.value.copyWith(isLaunching: false);
    }
  }

  Future<void> startPlay(String nickname) async {
    final clean = nickname.trim();
    final int platformCode = _isWindowsStandalone
        ? 1
        : (Platform.isIOS ? 3 : 2);
    final int launchTs = DateTime.now().toUtc().millisecondsSinceEpoch ~/ 1000;
    final String launchSig = UpdateService.sha256String(
      '$clean|$platformCode|$launchTs$_launcherAuthSecret',
    ).toUpperCase();

    state.value = state.value.copyWith(
      nickname: clean,
      isLaunching: true,
      syncStatus: 'Connecting as $clean to ${state.value.serverHost}:${state.value.serverPort}...',
    );
    if (_isWindowsStandalone) {
      await Future<void>.delayed(const Duration(milliseconds: 450));
      final err = await _winBackend.launchGame(
        nickname: clean,
        serverHost: state.value.serverHost,
        serverPort: state.value.serverPort,
        launchTs: launchTs,
        launchSig: launchSig,
        onCrashDetected: (log) {
          state.value = state.value.copyWith(hasCrashLog: true, crashLog: log);
        },
      );
      if (err != null) {
        state.value = state.value.copyWith(isLaunching: false, syncStatus: err);
      } else {
        state.value = state.value.copyWith(syncStatus: 'Launching gtasa.exe as $clean...');
        unawaited(
          Future<void>.delayed(const Duration(milliseconds: 2200), () {
            if (state.value.isLaunching) {
              state.value = state.value.copyWith(
                isLaunching: false,
                syncStatus: 'Game launched as $clean',
              );
            }
          }),
        );
      }
      return;
    }
    if (!_attachedToNative) {
      await Future<void>.delayed(const Duration(milliseconds: 1200));
      state.value = state.value.copyWith(
        isLaunching: false,
        syncStatus: 'Launching as $clean (Preview)...',
      );
      return;
    }
    try {
      await _channel.invokeMethod('startPlay', {
        'nickname': clean,
        'serverHost': state.value.serverHost,
        'serverPort': state.value.serverPort,
        'launchTs': launchTs,
        'launchSig': launchSig,
      });
    } catch (e) {
      state.value = state.value.copyWith(
        isLaunching: false,
        syncStatus: 'Launch error: $e',
      );
    }
  }

  Future<void> syncGameData() async {
    final st = state.value;
    if (st.isSyncing) return;
    state.value = st.copyWith(
      isSyncing: true,
      syncProgress: 0.02,
      syncStatus: 'Checking game data manifest...',
    );

    if (st.dataDir.trim().isNotEmpty && st.apiBaseUrl.trim().isNotEmpty) {
      try {
        await UpdateService.syncGamedata(
          apiBaseUrl: st.apiBaseUrl,
          dataDir: st.dataDir,
          onProgress: (p, msg) {
            state.value = state.value.copyWith(
              isSyncing: p < 1.0,
              syncProgress: p,
              syncStatus: msg,
            );
          },
        );
        state.value = state.value.copyWith(
          isSyncing: false,
          dataReady: true,
          syncProgress: 1.0,
          syncStatus: 'All game files verified!',
        );
        return;
      } catch (e) {
        // If local files were already verified, don't block play when update server is temporarily unreachable
        state.value = state.value.copyWith(
          isSyncing: false,
          syncStatus: st.dataReady ? 'Offline — using verified local files' : 'Sync error: $e',
        );
        return;
      }
    }

    if (!_attachedToNative) {
      await Future<void>.delayed(const Duration(milliseconds: 500));
      state.value = state.value.copyWith(
        isSyncing: false,
        dataReady: true,
        syncProgress: 1.0,
        syncStatus: 'All game files verified!',
      );
      return;
    }
    try {
      await _channel.invokeMethod('syncGameData');
    } catch (_) {}
  }

  Future<void> queryServerStatus() async {
    if (_isWindowsStandalone) {
      final st = state.value;
      final res = await _winBackend.queryServer(st.serverHost, st.serverPort);
      state.value = state.value.copyWith(
        serverOnline: res.online,
        onlinePlayers: res.players,
        maxPlayers: res.maxPlayers,
        pingMs: res.pingMs,
        serverName: res.hostname.isNotEmpty ? res.hostname : st.serverName,
        gamemode: res.gamemode.isNotEmpty ? res.gamemode : st.gamemode,
      );
      return;
    }
    if (!_attachedToNative) return;
    try {
      final res = await _channel.invokeMapMethod<dynamic, dynamic>('queryServerStatus');
      if (res != null) {
        state.value = state.value.mergeMap(res);
      }
    } catch (_) {}
  }

  Future<void> requestMicPermission() async {
    if (!_attachedToNative) {
      state.value = state.value.copyWith(micPermissionGranted: true);
      return;
    }
    try {
      final granted = await _channel.invokeMethod<bool>('requestMicPermission');
      if (granted != null) {
        state.value = state.value.copyWith(micPermissionGranted: granted);
      }
    } catch (_) {}
  }

  Future<void> clearCache() async {
    if (_isWindowsStandalone) {
      await _winBackend.clearCache();
      state.value = state.value.copyWith(syncStatus: 'Manifest cache cleared');
      return;
    }
    if (!_attachedToNative) {
      state.value = state.value.copyWith(syncStatus: 'Cache cleared (Preview)');
      return;
    }
    try {
      await _channel.invokeMethod('clearCache');
    } catch (_) {}
  }

  Future<void> openUrl(String url) async {
    if (url.isEmpty) return;
    if (_isWindowsStandalone) {
      await _winBackend.openUrl(url);
      return;
    }
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('openUrl', {'url': url});
    } catch (_) {}
  }

  Future<void> downloadAndInstallUpdate() async {
    final st = state.value;
    final url = st.updateUrl.trim();
    if (url.isEmpty || st.isSyncing) return;

    if (_isWindowsStandalone) {
      state.value = state.value.copyWith(
        isSyncing: true,
        syncProgress: 0.02,
        syncStatus: 'Downloading update ${st.updateVersion}...',
      );
      await _winBackend.downloadAndInstallUpdate(
        url: url,
        version: st.updateVersion,
        expectedSha256: st.updateSha256,
        onProgress: (p, msg) {
          state.value = state.value.copyWith(
            isSyncing: p > 0 && p < 1.0,
            syncProgress: p,
            syncStatus: msg,
          );
        },
      );
      return;
    }

    // iOS OTA manifest links (itms-services://) open directly in iOS installer
    if (url.toLowerCase().startsWith('itms-services://')) {
      await openUrl(url);
      return;
    }

    final lowerNoQuery = url.toLowerCase().split('?').first;
    final isDirectRelease = lowerNoQuery.contains('/api/v1/releases/') ||
        lowerNoQuery.endsWith('.apk') ||
        lowerNoQuery.endsWith('.ipa');

    if (!kIsWeb && _attachedToNative && isDirectRelease && (Platform.isAndroid || Platform.isIOS)) {
      state.value = state.value.copyWith(
        isSyncing: true,
        syncProgress: 0.02,
        syncStatus: 'Downloading update ${st.updateVersion}...',
      );
      try {
        final cacheDir = await _channel.invokeMethod<String>('getUpdateCacheDir');
        final baseDir = (cacheDir != null && cacheDir.isNotEmpty)
            ? cacheDir
            : Directory.systemTemp.path;
        final ext = Platform.isAndroid ? 'apk' : 'ipa';
        final ver = st.updateVersion.isNotEmpty ? st.updateVersion : 'latest';
        final destPath = '$baseDir${Platform.pathSeparator}RealLife-SA-MP-$ver.$ext';

        await UpdateService.downloadReleaseFile(
          url: url,
          destPath: destPath,
          expectedSha256: st.updateSha256,
          label: 'update $ver',
          onProgress: (p, msg) {
            state.value = state.value.copyWith(
              isSyncing: true,
              syncProgress: p,
              syncStatus: msg,
            );
          },
        );

        if (Platform.isAndroid) {
          state.value = state.value.copyWith(
            isSyncing: false,
            syncProgress: 1.0,
            syncStatus: 'Opening Android installer...',
          );
          await _channel.invokeMethod('installApk', {'path': destPath});
        } else {
          state.value = state.value.copyWith(
            isSyncing: false,
            syncProgress: 1.0,
            syncStatus: 'Opening IPA share sheet (AltStore / SideStore / Files)...',
          );
          await _channel.invokeMethod('shareFile', {'path': destPath});
        }
        return;
      } catch (e) {
        state.value = state.value.copyWith(
          isSyncing: false,
          syncStatus: 'Update download failed: $e',
        );
        return;
      }
    }

    await openUrl(url);
  }

  Future<String> getCrashLog() async {
    if (_isWindowsStandalone) {
      final log = await _winBackend.readCrashLog();
      state.value = state.value.copyWith(
        hasCrashLog: log.trim().isNotEmpty,
        crashLog: log,
      );
      return log;
    }
    if (!_attachedToNative) {
      return state.value.crashLog;
    }
    try {
      final log = await _channel.invokeMethod<String>('getCrashLog') ?? '';
      state.value = state.value.copyWith(
        hasCrashLog: log.trim().isNotEmpty,
        crashLog: log,
      );
      return log;
    } catch (_) {
      return '';
    }
  }

  Future<void> clearCrashLog() async {
    state.value = state.value.copyWith(hasCrashLog: false, crashLog: '');
    if (_isWindowsStandalone) {
      await _winBackend.clearCrashLog();
      return;
    }
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('clearCrashLog');
    } catch (_) {}
  }

  /// Shares the crash log as a `.txt` file via native OS share sheet (Android/iOS ->
  /// Telegram, Discord, etc.) or exports & reveals `RealLifeSA-crash-log.txt` on Windows PC.
  Future<bool> shareCrashLogAsTxt({String? logText}) async {
    final text = (logText != null && logText.trim().isNotEmpty)
        ? logText
        : state.value.crashLog;
    if (text.trim().isEmpty) return false;
    if (_isWindowsStandalone) {
      final saved = await _winBackend.shareCrashLogAsTxt(text);
      return saved != null;
    }
    if (!_attachedToNative) return false;
    try {
      final ok = await _channel.invokeMethod<bool>('shareCrashLog', {
        'text': text,
        'filename': 'RealLifeSA-crash-log.txt',
      });
      return ok ?? true;
    } catch (_) {
      return false;
    }
  }
}
