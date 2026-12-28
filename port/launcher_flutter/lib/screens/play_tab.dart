import 'package:material_ui/material_ui.dart';
import '../bridge/launcher_bridge.dart';
import '../theme/rl_tokens.dart';
import '../widgets/glass_widgets.dart';

class PlayTab extends StatefulWidget {
  final LauncherState state;
  final VoidCallback onOpenCrashLog;

  const PlayTab({
    super.key,
    required this.state,
    required this.onOpenCrashLog,
  });

  @override
  State<PlayTab> createState() => _PlayTabState();
}

class _PlayTabState extends State<PlayTab> {
  late final TextEditingController _nickCtrl;
  String? _nickError;

  @override
  void initState() {
    super.initState();
    _nickCtrl = TextEditingController(text: widget.state.nickname);
  }

  @override
  void didUpdateWidget(covariant PlayTab oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.state.nickname != widget.state.nickname &&
        _nickCtrl.text != widget.state.nickname) {
      _nickCtrl.text = widget.state.nickname;
    }
  }

  @override
  void dispose() {
    _nickCtrl.dispose();
    super.dispose();
  }

  void _onPlayPressed() {
    final nick = _nickCtrl.text.trim();
    if (nick.length < 3 || nick.length > 20 || nick.contains(' ')) {
      setState(() {
        _nickError = 'Use 3–20 characters with no spaces (e.g. Marcus_Vance)';
      });
      return;
    }
    setState(() => _nickError = null);
    LauncherBridge.instance.saveNickname(nick);
    LauncherBridge.instance.startPlay(nick);
  }

  bool _isErrorStatus(String status) {
    final s = status.toLowerCase();
    return s.contains('error') ||
        s.contains('failed') ||
        s.contains('not found') ||
        s.contains('missing') ||
        s.contains('unable');
  }

  @override
  Widget build(BuildContext context) {
    final st = widget.state;

    return LayoutBuilder(
      builder: (context, constraints) {
        final compact = constraints.maxWidth < RLTokens.compactBreakpoint;
        final hPad = compact ? 14.0 : 24.0;

        return SingleChildScrollView(
          padding: EdgeInsets.fromLTRB(hPad, 14, hPad, compact ? 14 : 22),
          child: ConstrainedBox(
            constraints: BoxConstraints(
              minHeight:
                  (constraints.maxHeight - (compact ? 28 : 36)).clamp(0.0, double.infinity),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                // Top Contextual Banners (Crash / Maintenance / Update)
                _buildAlertStack(st),

                const SizedBox(height: 20),

                // Bottom-Anchored Open Editorial Hero + Docked Launch Command Bar
                Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Container(
                          width: 22,
                          height: 2,
                          decoration: BoxDecoration(
                            color: RLTokens.accent,
                            borderRadius: BorderRadius.circular(2),
                          ),
                        ),
                        const SizedBox(width: 10),
                        Flexible(
                          child: Text(
                            '${st.serverName.toUpperCase()}  ·  ${st.gamemode.toUpperCase()}',
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(
                              color: RLTokens.accent,
                              fontSize: 11,
                              fontWeight: FontWeight.w800,
                              letterSpacing: 1.8,
                            ),
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 10),
                    Text(
                      'REAL LIFE ROLEPLAY',
                      style: TextStyle(
                        fontSize: compact ? 28 : 42,
                        height: 0.98,
                        fontWeight: FontWeight.w900,
                        letterSpacing: -1.1,
                        color: RLTokens.textPrimary,
                      ),
                    ),
                    const SizedBox(height: 10),

                    // Clean Inline Metadata Strip (no redundant boxes)
                    Wrap(
                      spacing: 14,
                      runSpacing: 6,
                      crossAxisAlignment: WrapCrossAlignment.center,
                      children: [
                        _InlineStat(
                          icon: Icons.people_outline_rounded,
                          text: st.serverOnline
                              ? '${st.onlinePlayers} / ${st.maxPlayers} Online'
                              : 'Server Standby',
                          accentColor: st.serverOnline
                              ? RLTokens.statusOnline
                              : RLTokens.textMuted,
                        ),
                        _InlineStat(
                          icon: Icons.speed_rounded,
                          text: st.serverOnline ? '${st.pingMs} ms' : 'Ready',
                        ),
                        _InlineStat(
                          icon: Icons.mic_none_rounded,
                          text: st.voiceEnabled
                              ? '48 kHz Voice'
                              : 'Voice Muted',
                        ),
                        _InlineStat(
                          icon: st.isSyncing
                              ? Icons.sync_rounded
                              : (st.dataReady
                                  ? Icons.verified_outlined
                                  : Icons.cloud_download_outlined),
                          text: st.isSyncing
                              ? 'Verifying...'
                              : (st.dataReady ? 'Files Verified' : 'Sync Needed'),
                          accentColor: st.isSyncing
                              ? RLTokens.accent
                              : (st.dataReady
                                  ? RLTokens.statusOnline
                                  : RLTokens.crownGold),
                        ),
                      ],
                    ),

                    const SizedBox(height: 18),

                    // Unified Bottom Launch Command Dock
                    GlassSurface(
                      elevated: true,
                      padding: EdgeInsets.symmetric(
                        horizontal: compact ? 12 : 16,
                        vertical: compact ? 10 : 12,
                      ),
                      borderRadius: RLTokens.radiusMd,
                      color: RLTokens.surfaceElevated,
                      borderColor: RLTokens.borderMedium,
                      child: compact
                          ? _buildCompactDock(st)
                          : _buildWideDock(st),
                    ),

                    if (_nickError != null) ...[
                      const SizedBox(height: 8),
                      Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          const Icon(
                            Icons.info_outline_rounded,
                            color: RLTokens.statusDanger,
                            size: 14,
                          ),
                          const SizedBox(width: 6),
                          Flexible(
                            child: Text(
                              _nickError!,
                              style: const TextStyle(
                                color: RLTokens.statusDanger,
                                fontSize: 11.5,
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                          ),
                        ],
                      ),
                    ],

                    if (st.isSyncing) ...[
                      const SizedBox(height: 12),
                      Row(
                        children: [
                          Expanded(
                            child: ClipRRect(
                              borderRadius: BorderRadius.circular(2),
                              child: LinearProgressIndicator(
                                value: st.syncProgress.clamp(0.0, 1.0),
                                minHeight: 3,
                                backgroundColor: const Color(0x22FFFFFF),
                                valueColor: const AlwaysStoppedAnimation<Color>(
                                  RLTokens.accent,
                                ),
                              ),
                            ),
                          ),
                          const SizedBox(width: 12),
                          Flexible(
                            child: Text(
                              '${st.syncStatus}  ·  ${(st.syncProgress * 100).round()}%',
                              maxLines: 1,
                              overflow: TextOverflow.ellipsis,
                              style: const TextStyle(
                                color: RLTokens.textSecondary,
                                fontSize: 11.5,
                                fontWeight: FontWeight.w700,
                                fontFeatures: [FontFeature.tabularFigures()],
                              ),
                            ),
                          ),
                        ],
                      ),
                    ] else if (_isErrorStatus(st.syncStatus)) ...[
                      const SizedBox(height: 8),
                      Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          const Icon(
                            Icons.error_outline_rounded,
                            color: RLTokens.statusDanger,
                            size: 14,
                          ),
                          const SizedBox(width: 6),
                          Flexible(
                            child: Text(
                              st.syncStatus,
                              maxLines: 2,
                              overflow: TextOverflow.ellipsis,
                              style: const TextStyle(
                                color: RLTokens.statusDanger,
                                fontSize: 11.5,
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                          ),
                        ],
                      ),
                    ],
                  ],
                ),
              ],
            ),
          ),
        );
      },
    );
  }

  Widget _buildWideDock(LauncherState st) {
    final showRetry = !st.isSyncing && !st.dataReady;
    return Row(
      children: [
        // Character Identity Input
        Expanded(
          flex: 5,
          child: _buildIdentityField(),
        ),
        if (showRetry) ...[
          const SizedBox(width: 12),
          _buildSyncButton(st),
        ],
        const SizedBox(width: 10),
        // Primary Sapphire Launch CTA
        _buildPlayButton(st),
      ],
    );
  }

  Widget _buildCompactDock(LauncherState st) {
    final showRetry = !st.isSyncing && !st.dataReady;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      mainAxisSize: MainAxisSize.min,
      children: [
        _buildIdentityField(),
        const SizedBox(height: 10),
        Row(
          children: [
            if (showRetry) ...[
              _buildSyncButton(st),
              const SizedBox(width: 8),
            ],
            Expanded(child: _buildPlayButton(st, expand: true)),
          ],
        ),
      ],
    );
  }

  Widget _buildIdentityField() {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      mainAxisSize: MainAxisSize.min,
      children: [
        const Padding(
          padding: EdgeInsets.only(left: 2, bottom: 4),
          child: Text(
            'CHARACTER NAME',
            style: TextStyle(
              color: RLTokens.textMuted,
              fontSize: 9.5,
              fontWeight: FontWeight.w800,
              letterSpacing: 1.2,
            ),
          ),
        ),
        Container(
          height: RLTokens.minTouchTarget,
          padding: const EdgeInsets.symmetric(horizontal: 12),
          decoration: BoxDecoration(
            color: RLTokens.surfaceInset,
            borderRadius: BorderRadius.circular(RLTokens.radiusSm),
            border: Border.all(
              color: _nickError != null
                  ? RLTokens.statusDanger
                  : RLTokens.borderSubtle,
            ),
          ),
          child: Row(
            children: [
              const Icon(
                Icons.person_outline_rounded,
                color: RLTokens.accent,
                size: 18,
              ),
              const SizedBox(width: 9),
              Expanded(
                child: TextField(
                  controller: _nickCtrl,
                  onChanged: (_) {
                    if (_nickError != null) {
                      setState(() => _nickError = null);
                    }
                  },
                  onSubmitted: (_) => _onPlayPressed(),
                  style: const TextStyle(
                    color: RLTokens.textPrimary,
                    fontSize: 13.5,
                    fontWeight: FontWeight.w700,
                  ),
                  decoration: const InputDecoration(
                    hintText: 'Marcus_Vance',
                    hintStyle: TextStyle(
                      color: RLTokens.textMuted,
                      fontSize: 13,
                      fontWeight: FontWeight.w500,
                    ),
                    border: InputBorder.none,
                    isDense: true,
                    contentPadding: EdgeInsets.zero,
                  ),
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }

  Widget _buildSyncButton(LauncherState st) {
    return Padding(
      padding: const EdgeInsets.only(top: 15),
      child: ScaleTap(
        onTap: st.isSyncing ? null : () => LauncherBridge.instance.syncGameData(),
        semanticLabel: st.dataReady
            ? 'Game files verified, tap to re-check'
            : 'Sync game data',
        child: Container(
          height: RLTokens.minTouchTarget,
          padding: const EdgeInsets.symmetric(horizontal: 14),
          decoration: BoxDecoration(
            color: Colors.transparent,
            borderRadius: BorderRadius.circular(RLTokens.radiusSm),
            border: Border.all(
              color: st.dataReady ? RLTokens.borderMedium : RLTokens.crownGold,
            ),
          ),
          child: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                st.dataReady ? Icons.verified_outlined : Icons.sync_rounded,
                color: st.dataReady ? RLTokens.statusOnline : RLTokens.crownGold,
                size: 16,
              ),
              const SizedBox(width: 7),
              Text(
                st.dataReady ? 'VERIFIED' : 'SYNC DATA',
                style: const TextStyle(
                  color: RLTokens.textPrimary,
                  fontSize: 11.5,
                  fontWeight: FontWeight.w800,
                  letterSpacing: 0.7,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  Widget _buildPlayButton(LauncherState st, {bool expand = false}) {
    final disabled = st.isSyncing || st.isLaunching || st.maintenance;
    final label = st.forceUpdate
        ? 'UPDATE'
        : st.maintenance
            ? 'MAINTENANCE'
            : st.isLaunching
                ? 'LAUNCHING'
                : st.isSyncing
                    ? 'SYNCING'
                    : 'PLAY NOW';

    final btn = ScaleTap(
      onTap: disabled
          ? null
          : (st.forceUpdate
              ? () => LauncherBridge.instance.downloadAndInstallUpdate()
              : _onPlayPressed),
      semanticLabel: label,
      child: Container(
        height: RLTokens.minTouchTarget,
        padding: const EdgeInsets.symmetric(horizontal: 26),
        decoration: BoxDecoration(
          color: disabled
              ? RLTokens.accent.withValues(alpha: 0.45)
              : RLTokens.accent,
          borderRadius: BorderRadius.circular(RLTokens.radiusSm),
        ),
        child: Row(
          mainAxisSize: expand ? MainAxisSize.max : MainAxisSize.min,
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Icon(
              st.forceUpdate
                  ? Icons.system_update_rounded
                  : st.maintenance
                      ? Icons.lock_rounded
                      : Icons.play_arrow_rounded,
              color: RLTokens.textOnAccent,
              size: 20,
            ),
            const SizedBox(width: 6),
            Text(
              label,
              style: const TextStyle(
                color: RLTokens.textOnAccent,
                fontSize: 13,
                fontWeight: FontWeight.w900,
                letterSpacing: 1.0,
              ),
            ),
          ],
        ),
      ),
    );

    return expand ? btn : Padding(padding: const EdgeInsets.only(top: 15), child: btn);
  }

  Widget _buildAlertStack(LauncherState st) {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      mainAxisSize: MainAxisSize.min,
      children: [
        if (st.hasCrashLog)
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: ScaleTap(
              onTap: widget.onOpenCrashLog,
              semanticLabel: 'Open previous session crash logs',
              child: GlassSurface(
                padding: const EdgeInsets.symmetric(
                  horizontal: 13,
                  vertical: 9,
                ),
                borderRadius: RLTokens.radiusSm,
                color: const Color(0xCC2A1014),
                borderColor: RLTokens.statusDanger.withValues(alpha: 0.55),
                child: Row(
                  mainAxisSize: MainAxisSize.min,
                  children: const [
                    Icon(
                      Icons.bug_report_outlined,
                      color: RLTokens.statusDanger,
                      size: 16,
                    ),
                    SizedBox(width: 8),
                    Flexible(
                      child: Text(
                        'PREVIOUS SESSION CRASHED  ·  VIEW LOGS',
                        maxLines: 1,
                        overflow: TextOverflow.ellipsis,
                        style: TextStyle(
                          color: RLTokens.textPrimary,
                          fontSize: 11,
                          fontWeight: FontWeight.w800,
                          letterSpacing: 0.6,
                        ),
                      ),
                    ),
                    SizedBox(width: 8),
                    Icon(
                      Icons.arrow_forward_rounded,
                      color: RLTokens.statusDanger,
                      size: 14,
                    ),
                  ],
                ),
              ),
            ),
          ),
        if (st.maintenance)
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: GlassSurface(
              padding: const EdgeInsets.symmetric(horizontal: 13, vertical: 9),
              borderRadius: RLTokens.radiusSm,
              color: const Color(0xCC2A1E0E),
              borderColor: RLTokens.crownGold.withValues(alpha: 0.55),
              child: Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  const Icon(
                    Icons.construction_rounded,
                    color: RLTokens.crownGold,
                    size: 16,
                  ),
                  const SizedBox(width: 8),
                  Flexible(
                    child: Text(
                      st.maintenanceMessage.isNotEmpty
                          ? 'MAINTENANCE  ·  ${st.maintenanceMessage}'
                          : 'SERVER MAINTENANCE IN PROGRESS',
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: RLTokens.textPrimary,
                        fontSize: 11,
                        fontWeight: FontWeight.w800,
                        letterSpacing: 0.6,
                      ),
                    ),
                  ),
                ],
              ),
            ),
          ),
        if (st.updateAvailable)
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: ScaleTap(
              onTap: st.isSyncing
                  ? null
                  : () => LauncherBridge.instance.downloadAndInstallUpdate(),
              semanticLabel: st.forceUpdate
                  ? 'Required launcher update'
                  : 'Download launcher update',
              child: GlassSurface(
                padding: const EdgeInsets.symmetric(
                  horizontal: 13,
                  vertical: 9,
                ),
                borderRadius: RLTokens.radiusSm,
                color: st.forceUpdate
                    ? const Color(0xCC2D1214)
                    : const Color(0xCC0E1E33),
                borderColor: (st.forceUpdate
                        ? RLTokens.statusDanger
                        : RLTokens.accent)
                    .withValues(alpha: 0.6),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Row(
                      mainAxisSize: MainAxisSize.min,
                      children: [
                        Icon(
                          Icons.system_update_rounded,
                          color: st.forceUpdate
                              ? RLTokens.statusDanger
                              : RLTokens.accent,
                          size: 16,
                        ),
                        const SizedBox(width: 8),
                        Flexible(
                          child: Text(
                            st.forceUpdate
                                ? 'UPDATE ${st.updateVersion} REQUIRED  ·  DOWNLOAD NOW'
                                : 'UPDATE ${st.updateVersion} AVAILABLE  ·  INSTALL',
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(
                              color: RLTokens.textPrimary,
                              fontSize: 11,
                              fontWeight: FontWeight.w800,
                              letterSpacing: 0.6,
                            ),
                          ),
                        ),
                      ],
                    ),
                    if (st.updateChangelog.trim().isNotEmpty) ...[
                      const SizedBox(height: 4),
                      Text(
                        st.updateChangelog,
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                          color: RLTokens.textSecondary,
                          fontSize: 10.5,
                          fontWeight: FontWeight.w500,
                        ),
                      ),
                    ],
                  ],
                ),
              ),
            ),
          ),
      ],
    );
  }
}

class _InlineStat extends StatelessWidget {
  final IconData icon;
  final String text;
  final Color? accentColor;

  const _InlineStat({
    required this.icon,
    required this.text,
    this.accentColor,
  });

  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Icon(icon, size: 14, color: accentColor ?? RLTokens.textMuted),
        const SizedBox(width: 5),
        Text(
          text,
          style: TextStyle(
            color: accentColor ?? RLTokens.textSecondary,
            fontSize: 12,
            fontWeight: FontWeight.w600,
            fontFeatures: const [FontFeature.tabularFigures()],
          ),
        ),
      ],
    );
  }
}
