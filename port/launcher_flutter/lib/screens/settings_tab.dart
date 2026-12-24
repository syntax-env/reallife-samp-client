import 'package:material_ui/material_ui.dart';
import '../bridge/launcher_bridge.dart';
import '../theme/rl_tokens.dart';
import '../widgets/glass_widgets.dart';

class SettingsTab extends StatefulWidget {
  final LauncherState state;

  const SettingsTab({super.key, required this.state});

  @override
  State<SettingsTab> createState() => _SettingsTabState();
}

class _SettingsTabState extends State<SettingsTab> {
  late final TextEditingController _serverCtrl;
  static const List<int> _fpsOptions = [30, 60, 90, 120];
  static const List<String> _qualityOptions = ['Low', 'Med', 'High', 'Ultra'];

  bool _endpointSaved = false;
  bool _cacheCleared = false;
  String? _endpointError;

  @override
  void initState() {
    super.initState();
    _serverCtrl = TextEditingController(
      text: '${widget.state.serverHost}:${widget.state.serverPort}',
    );
  }

  @override
  void didUpdateWidget(covariant SettingsTab oldWidget) {
    super.didUpdateWidget(oldWidget);
    final oldAddr = '${oldWidget.state.serverHost}:${oldWidget.state.serverPort}';
    final newAddr = '${widget.state.serverHost}:${widget.state.serverPort}';
    if (oldAddr != newAddr && _serverCtrl.text == oldAddr) {
      _serverCtrl.text = newAddr;
    }
  }

  @override
  void dispose() {
    _serverCtrl.dispose();
    super.dispose();
  }

  void _applyServerAddress() {
    final raw = _serverCtrl.text.trim();
    if (raw.isEmpty) {
      setState(() => _endpointError = 'Enter host:port (e.g. 192.168.137.1:7777)');
      return;
    }
    final parts = raw.split(':');
    final host = parts[0].trim();
    final port = parts.length > 1 ? int.tryParse(parts[1].trim()) : 7777;
    if (host.isEmpty || port == null || port < 1 || port > 65535) {
      setState(() => _endpointError = 'Invalid server address or port');
      return;
    }
    setState(() {
      _endpointError = null;
      _endpointSaved = true;
    });
    LauncherBridge.instance.saveSettings(serverHost: host, serverPort: port);
    Future<void>.delayed(const Duration(milliseconds: 1800), () {
      if (mounted) setState(() => _endpointSaved = false);
    });
  }

  void _handleClearCache() {
    LauncherBridge.instance.clearCache();
    setState(() => _cacheCleared = true);
    Future<void>.delayed(const Duration(milliseconds: 1800), () {
      if (mounted) setState(() => _cacheCleared = false);
    });
  }

  @override
  Widget build(BuildContext context) {
    final st = widget.state;
    final normQuality =
        st.graphicsQuality == 'Medium' ? 'Med' : st.graphicsQuality;

    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: RLTokens.maxContentWidth),
        child: Padding(
          padding: const EdgeInsets.fromLTRB(24, 16, 24, 22),
          child: GlassSurface(
            elevated: true,
            padding: const EdgeInsets.all(20),
            borderRadius: RLTokens.radiusMd,
            color: RLTokens.surfaceElevated,
            borderColor: RLTokens.borderSubtle,
            child: LayoutBuilder(
              builder: (context, constraints) {
                final compact =
                    constraints.maxWidth < RLTokens.compactBreakpoint;
                final left = _buildControls(st, normQuality);
                final right = _buildSystem(st, compact: compact);

                if (compact) {
                  return SingleChildScrollView(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        left,
                        const Padding(
                          padding: EdgeInsets.symmetric(vertical: 16),
                          child: Divider(
                            height: 1,
                            color: RLTokens.borderSubtle,
                          ),
                        ),
                        right,
                      ],
                    ),
                  );
                }

                return Row(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    Expanded(
                      flex: 58,
                      child: SingleChildScrollView(child: left),
                    ),
                    Container(
                      width: 1,
                      margin: const EdgeInsets.symmetric(horizontal: 22),
                      color: RLTokens.borderSubtle,
                    ),
                    Expanded(flex: 42, child: right),
                  ],
                );
              },
            ),
          ),
        ),
      ),
    );
  }

  Widget _buildControls(LauncherState st, String normQuality) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        const Text(
          'CONNECTION & PERFORMANCE',
          style: TextStyle(
            color: RLTokens.accent,
            fontSize: 10.5,
            fontWeight: FontWeight.w800,
            letterSpacing: 1.6,
          ),
        ),
        const SizedBox(height: 14),
        const Text(
          'SERVER ENDPOINT',
          style: TextStyle(
            color: RLTokens.textMuted,
            fontSize: 10,
            fontWeight: FontWeight.w800,
            letterSpacing: 1.2,
          ),
        ),
        const SizedBox(height: 6),
        Row(
          children: [
            Expanded(
              child: SizedBox(
                height: RLTokens.minTouchTarget,
                child: TextField(
                  controller: _serverCtrl,
                  onChanged: (_) {
                    if (_endpointError != null) {
                      setState(() => _endpointError = null);
                    }
                  },
                  onSubmitted: (_) => _applyServerAddress(),
                  style: const TextStyle(
                    color: RLTokens.textPrimary,
                    fontSize: 13,
                    fontWeight: FontWeight.w700,
                    fontFeatures: [FontFeature.tabularFigures()],
                  ),
                  decoration: InputDecoration(
                    filled: true,
                    fillColor: RLTokens.surfaceInset,
                    contentPadding: const EdgeInsets.symmetric(
                      horizontal: 12,
                      vertical: 11,
                    ),
                    border: OutlineInputBorder(
                      borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                      borderSide: const BorderSide(
                        color: RLTokens.borderSubtle,
                      ),
                    ),
                    enabledBorder: OutlineInputBorder(
                      borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                      borderSide: BorderSide(
                        color: _endpointError != null
                            ? RLTokens.statusDanger
                            : RLTokens.borderSubtle,
                      ),
                    ),
                    focusedBorder: OutlineInputBorder(
                      borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                      borderSide: const BorderSide(color: RLTokens.accent),
                    ),
                  ),
                ),
              ),
            ),
            const SizedBox(width: 8),
            ScaleTap(
              onTap: _applyServerAddress,
              semanticLabel: 'Save server endpoint',
              child: Container(
                height: RLTokens.minTouchTarget,
                padding: const EdgeInsets.symmetric(horizontal: 16),
                decoration: BoxDecoration(
                  color: _endpointSaved
                      ? RLTokens.statusOnline
                      : RLTokens.accent,
                  borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                ),
                alignment: Alignment.center,
                child: Text(
                  _endpointSaved ? 'SAVED' : 'APPLY',
                  style: const TextStyle(
                    color: RLTokens.textOnAccent,
                    fontSize: 11.5,
                    fontWeight: FontWeight.w900,
                    letterSpacing: 0.7,
                  ),
                ),
              ),
            ),
          ],
        ),
        if (_endpointError != null) ...[
          const SizedBox(height: 5),
          Text(
            _endpointError!,
            style: const TextStyle(
              color: RLTokens.statusDanger,
              fontSize: 11,
              fontWeight: FontWeight.w600,
            ),
          ),
        ],
        const SizedBox(height: 16),
        const Text(
          'FRAME RATE LIMIT',
          style: TextStyle(
            color: RLTokens.textMuted,
            fontSize: 10,
            fontWeight: FontWeight.w800,
            letterSpacing: 1.2,
          ),
        ),
        const SizedBox(height: 6),
        CleanSegmented<int>(
          options: _fpsOptions,
          selected: _fpsOptions.contains(st.fpsLimit) ? st.fpsLimit : 60,
          labelBuilder: (v) => '$v FPS',
          onChanged: (v) => LauncherBridge.instance.saveSettings(fpsLimit: v),
        ),
        const SizedBox(height: 16),
        const Text(
          'GRAPHICS PRESET',
          style: TextStyle(
            color: RLTokens.textMuted,
            fontSize: 10,
            fontWeight: FontWeight.w800,
            letterSpacing: 1.2,
          ),
        ),
        const SizedBox(height: 6),
        CleanSegmented<String>(
          options: _qualityOptions,
          selected:
              _qualityOptions.contains(normQuality) ? normQuality : 'High',
          labelBuilder: (v) => v,
          onChanged: (v) => LauncherBridge.instance.saveSettings(
            graphicsQuality: v == 'Med' ? 'Medium' : v,
          ),
        ),
        const SizedBox(height: 16),
        const Divider(height: 1, color: RLTokens.borderSubtle),
        const SizedBox(height: 10),
        Row(
          children: [
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text(
                    'SampVoice Audio',
                    style: TextStyle(
                      color: RLTokens.textPrimary,
                      fontSize: 13.5,
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    st.micPermissionGranted
                        ? 'Microphone active · 48 kHz Opus'
                        : 'Microphone permission required',
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: TextStyle(
                      color: st.micPermissionGranted
                          ? RLTokens.statusOnline
                          : RLTokens.crownGold,
                      fontSize: 11.5,
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                ],
              ),
            ),
            Switch.adaptive(
              value: st.voiceEnabled,
              activeThumbColor: RLTokens.accent,
              onChanged: (v) {
                LauncherBridge.instance.saveSettings(voiceEnabled: v);
                if (v && !st.micPermissionGranted) {
                  LauncherBridge.instance.requestMicPermission();
                }
              },
            ),
          ],
        ),
      ],
    );
  }

  Widget _buildSystem(LauncherState st, {required bool compact}) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const Text(
          'INSTALLATION',
          style: TextStyle(
            color: RLTokens.accent,
            fontSize: 10.5,
            fontWeight: FontWeight.w800,
            letterSpacing: 1.6,
          ),
        ),
        const SizedBox(height: 14),
        _MetricRow(label: 'Client Build', value: 'v${st.appVersion}'),
        const Divider(height: 18, color: RLTokens.borderSubtle),
        _MetricRow(label: 'Platform', value: st.platform.toUpperCase()),
        const Divider(height: 18, color: RLTokens.borderSubtle),
        _MetricRow(
          label: 'Game Data',
          value: st.dataReady ? 'VERIFIED' : 'SYNC NEEDED',
          valueColor:
              st.dataReady ? RLTokens.statusOnline : RLTokens.crownGold,
        ),
        if (st.gamedataVersion.trim().isNotEmpty) ...[
          const Divider(height: 18, color: RLTokens.borderSubtle),
          _MetricRow(label: 'Data Version', value: st.gamedataVersion),
        ],
        if (st.dataDir.trim().isNotEmpty) ...[
          const Divider(height: 18, color: RLTokens.borderSubtle),
          Tooltip(
            message: st.dataDir,
            child: _MetricRow(label: 'Install Path', value: st.dataDir),
          ),
        ],
        if (compact) const SizedBox(height: 18) else const Spacer(),
        ScaleTap(
          onTap: st.isSyncing
              ? null
              : () => LauncherBridge.instance.syncGameData(),
          semanticLabel: 'Verify or repair game files',
          child: Container(
            height: RLTokens.minTouchTarget,
            decoration: BoxDecoration(
              color: st.isSyncing
                  ? RLTokens.accent.withValues(alpha: 0.45)
                  : RLTokens.accent,
              borderRadius: BorderRadius.circular(RLTokens.radiusSm),
            ),
            child: Row(
              mainAxisAlignment: MainAxisAlignment.center,
              children: const [
                Icon(
                  Icons.verified_outlined,
                  color: RLTokens.textOnAccent,
                  size: 17,
                ),
                SizedBox(width: 7),
                Text(
                  'VERIFY / REPAIR FILES',
                  style: TextStyle(
                    color: RLTokens.textOnAccent,
                    fontSize: 11.5,
                    fontWeight: FontWeight.w900,
                    letterSpacing: 0.8,
                  ),
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 8),
        Row(
          children: [
            Expanded(
              child: ScaleTap(
                onTap: _handleClearCache,
                semanticLabel: 'Clear launcher cache',
                child: Container(
                  height: RLTokens.minTouchTarget,
                  decoration: BoxDecoration(
                    color: _cacheCleared
                        ? RLTokens.statusOnlineSoft
                        : RLTokens.statusDangerSoft,
                    borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                    border: Border.all(
                      color: (_cacheCleared
                              ? RLTokens.statusOnline
                              : RLTokens.statusDanger)
                          .withValues(alpha: 0.45),
                    ),
                  ),
                  child: Row(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      Icon(
                        _cacheCleared
                            ? Icons.check_rounded
                            : Icons.cleaning_services_outlined,
                        color: _cacheCleared
                            ? RLTokens.statusOnline
                            : RLTokens.statusDanger,
                        size: 15,
                      ),
                      const SizedBox(width: 6),
                      Text(
                        _cacheCleared ? 'CLEARED' : 'CACHE',
                        style: TextStyle(
                          color: _cacheCleared
                              ? RLTokens.statusOnline
                              : RLTokens.statusDanger,
                          fontSize: 11,
                          fontWeight: FontWeight.w800,
                          letterSpacing: 0.7,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            ),
            const SizedBox(width: 8),
            Expanded(
              child: ScaleTap(
                onTap: () => LauncherBridge.instance.requestMicPermission(),
                semanticLabel: 'Check microphone permission',
                child: Container(
                  height: RLTokens.minTouchTarget,
                  decoration: BoxDecoration(
                    color: Colors.transparent,
                    borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                    border: Border.all(color: RLTokens.borderMedium),
                  ),
                  child: Row(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: const [
                      Icon(
                        Icons.mic_none_rounded,
                        color: RLTokens.statusOnline,
                        size: 16,
                      ),
                      SizedBox(width: 5),
                      Text(
                        'MIC CHECK',
                        style: TextStyle(
                          color: RLTokens.textPrimary,
                          fontSize: 11,
                          fontWeight: FontWeight.w800,
                          letterSpacing: 0.7,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            ),
          ],
        ),
      ],
    );
  }
}

class _MetricRow extends StatelessWidget {
  final String label;
  final String value;
  final Color? valueColor;

  const _MetricRow({required this.label, required this.value, this.valueColor});

  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Text(
          label,
          style: const TextStyle(
            color: RLTokens.textSecondary,
            fontSize: 12.5,
            fontWeight: FontWeight.w500,
          ),
        ),
        const SizedBox(width: 12),
        Flexible(
          child: Text(
            value,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            textAlign: TextAlign.end,
            style: TextStyle(
              color: valueColor ?? RLTokens.textPrimary,
              fontSize: 12.5,
              fontWeight: FontWeight.w800,
              fontFeatures: const [FontFeature.tabularFigures()],
            ),
          ),
        ),
      ],
    );
  }
}
