import 'dart:async';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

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
  final double syncProgress;
  final String syncStatus;
  final String appVersion;
  final bool updateAvailable;
  final String updateVersion;
  final String updateChangelog;
  final String updateUrl;
  final int fpsLimit;
  final String graphicsQuality;
  final bool voiceEnabled;
  final bool micPermissionGranted;
  final bool hasCrashLog;
  final String crashLog;

  const LauncherState({
    this.platform = 'mobile',
    this.nickname = '',
    this.serverHost = '192.168.100.210',
    this.serverPort = 7777,
    this.serverName = 'Real Life Roleplay',
    this.gamemode = 'RL-RP v2.6',
    this.onlinePlayers = 0,
    this.maxPlayers = 500,
    this.pingMs = 0,
    this.serverOnline = false,
    this.dataReady = false,
    this.isSyncing = false,
    this.syncProgress = 0.0,
    this.syncStatus = 'Ready to play',
    this.appVersion = '2.6.0',
    this.updateAvailable = false,
    this.updateVersion = '',
    this.updateChangelog = '',
    this.updateUrl = '',
    this.fpsLimit = 60,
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
    double? syncProgress,
    String? syncStatus,
    String? appVersion,
    bool? updateAvailable,
    String? updateVersion,
    String? updateChangelog,
    String? updateUrl,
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
      syncProgress: syncProgress ?? this.syncProgress,
      syncStatus: syncStatus ?? this.syncStatus,
      appVersion: appVersion ?? this.appVersion,
      updateAvailable: updateAvailable ?? this.updateAvailable,
      updateVersion: updateVersion ?? this.updateVersion,
      updateChangelog: updateChangelog ?? this.updateChangelog,
      updateUrl: updateUrl ?? this.updateUrl,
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
      serverHost: map['serverHost'] as String?,
      serverPort: (map['serverPort'] as num?)?.toInt(),
      serverName: map['serverName'] as String?,
      gamemode: map['gamemode'] as String?,
      onlinePlayers: (map['onlinePlayers'] as num?)?.toInt(),
      maxPlayers: (map['maxPlayers'] as num?)?.toInt(),
      pingMs: (map['pingMs'] as num?)?.toInt(),
      serverOnline: map['serverOnline'] as bool?,
      dataReady: map['dataReady'] as bool?,
      isSyncing: map['isSyncing'] as bool?,
      syncProgress: (map['syncProgress'] as num?)?.toDouble(),
      syncStatus: map['syncStatus'] as String?,
      appVersion: map['appVersion'] as String?,
      updateAvailable: map['updateAvailable'] as bool?,
      updateVersion: map['updateVersion'] as String?,
      updateChangelog: map['updateChangelog'] as String?,
      updateUrl: map['updateUrl'] as String?,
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

  final ValueNotifier<LauncherState> state = ValueNotifier<LauncherState>(
    const LauncherState(),
  );

  bool _attachedToNative = false;
  bool get isAttachedToNative => _attachedToNative;

  Future<void> initialize() async {
    try {
      final res = await _channel.invokeMapMethod<dynamic, dynamic>('getInitialState');
      if (res != null) {
        _attachedToNative = true;
        state.value = state.value.mergeMap(res);
      }
    } on MissingPluginException {
      // Standalone preview mode (e.g. Flutter Windows/Web/Emulator preview)
      _attachedToNative = false;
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
    } catch (_) {}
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
      serverHost: serverHost,
      serverPort: serverPort,
      fpsLimit: fpsLimit,
      graphicsQuality: graphicsQuality,
      voiceEnabled: voiceEnabled,
    );
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('saveSettings', {
        'serverHost': state.value.serverHost,
        'serverPort': state.value.serverPort,
        'fpsLimit': state.value.fpsLimit,
        'graphicsQuality': state.value.graphicsQuality,
        'voiceEnabled': state.value.voiceEnabled,
      });
      if (serverHost != null || serverPort != null) {
        unawaited(queryServerStatus());
      }
    } catch (_) {}
  }

  Future<void> startPlay(String nickname) async {
    final clean = nickname.trim();
    state.value = state.value.copyWith(nickname: clean);
    if (!_attachedToNative) {
      state.value = state.value.copyWith(syncStatus: 'Launching as $clean (Preview)...');
      return;
    }
    try {
      await _channel.invokeMethod('startPlay', {
        'nickname': clean,
        'serverHost': state.value.serverHost,
        'serverPort': state.value.serverPort,
      });
    } catch (_) {}
  }

  Future<void> syncGameData() async {
    state.value = state.value.copyWith(
      isSyncing: true,
      syncProgress: 0.05,
      syncStatus: 'Verifying game files...',
    );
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
    if (!_attachedToNative) {
      state.value = state.value.copyWith(syncStatus: 'Cache cleared (Preview)');
      return;
    }
    try {
      await _channel.invokeMethod('clearCache');
    } catch (_) {}
  }

  Future<void> openUrl(String url) async {
    if (!_attachedToNative || url.isEmpty) return;
    try {
      await _channel.invokeMethod('openUrl', {'url': url});
    } catch (_) {}
  }

  Future<String> getCrashLog() async {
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
    if (!_attachedToNative) return;
    try {
      await _channel.invokeMethod('clearCrashLog');
    } catch (_) {}
  }
}
