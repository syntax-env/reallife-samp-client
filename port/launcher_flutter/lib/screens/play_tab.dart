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
        final isWide = constraints.maxWidth >= RLTokens.wideBreakpoint;
        final isCompact = constraints.maxWidth < RLTokens.compactBreakpoint;
        final hPad = isCompact ? 16.0 : 26.0;

        return SingleChildScrollView(
          padding: EdgeInsets.fromLTRB(hPad, 10, hPad, 20),
          child: ConstrainedBox(
            constraints: BoxConstraints(
              minHeight: (constraints.maxHeight - 30).clamp(0.0, double.infinity),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: [
                // Top Contextual System Alerts (Crash / Maintenance / Update)
                Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (st.hasCrashLog)
                      Padding(
                        padding: const EdgeInsets.only(bottom: 8),
                        child: ScaleTap(
                          onTap: widget.onOpenCrashLog,
                          semanticLabel: 'Open previous session crash logs',
                          child: EditorialPanel(
                            padding: const EdgeInsets.symmetric(
                              horizontal: 14,
                              vertical: 10,
                            ),
                            borderRadius: RLTokens.radiusSm,
                            color: const Color(0xCC2C0B0E),
                            borderColor: RLTokens.statusDanger.withValues(
                              alpha: 0.55,
                            ),
                            child: Row(
                              mainAxisSize: MainAxisSize.min,
                              children: const [
                                Icon(
                                  Icons.bug_report_rounded,
                                  color: RLTokens.statusDanger,
                                  size: 16,
                                ),
                                SizedBox(width: 8),
                                Flexible(
                                  child: Text(
                                    'PREVIOUS SESSION CRASHED  ·  VIEW DIAGNOSTICS',
                                    maxLines: 1,
                                    overflow: TextOverflow.ellipsis,
                                    style: TextStyle(
                                      color: RLTokens.textPrimary,
                                      fontSize: 11,
                                      fontWeight: FontWeight.w800,
                                      letterSpacing: 0.7,
                                    ),
                                  ),
                                ),
                                SizedBox(width: 8),
                                Icon(
                                  Icons.arrow_forward_rounded,
                                  color: RLTokens.statusDanger,
                                  size: 15,
                                ),
                              ],
                            ),
                          ),
                        ),
                      ),
                    if (st.maintenance)
                      Padding(
                        padding: const EdgeInsets.only(bottom: 8),
                        child: EditorialPanel(
                          padding: const EdgeInsets.symmetric(
                            horizontal: 14,
                            vertical: 10,
                          ),
                          borderRadius: RLTokens.radiusSm,
                          color: const Color(0xCC2C0B0E),
                          borderColor: RLTokens.statusDanger.withValues(
                            alpha: 0.65,
                          ),
                          child: Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              const Icon(
                                Icons.construction_rounded,
                                color: RLTokens.statusDanger,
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
                              : () => LauncherBridge.instance
                                  .downloadAndInstallUpdate(),
                          semanticLabel: st.forceUpdate
                              ? 'Required launcher update'
                              : 'Download launcher update',
                          child: EditorialPanel(
                            padding: const EdgeInsets.symmetric(
                              horizontal: 14,
                              vertical: 10,
                            ),
                            borderRadius: RLTokens.radiusSm,
                            color: st.forceUpdate
                                ? const Color(0xCC33150B)
                                : const Color(0xCC0D2233),
                            borderColor: (st.forceUpdate
                                    ? RLTokens.statusDanger
                                    : RLTokens.statusInfo)
                                .withValues(alpha: 0.60),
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
                                          : RLTokens.statusInfo,
                                      size: 16,
                                    ),
                                    const SizedBox(width: 8),
                                    Flexible(
                                      child: Text(
                                        st.forceUpdate
                                            ? 'UPDATE ${st.updateVersion} REQUIRED  ·  TAP TO DOWNLOAD'
                                            : 'UPDATE ${st.updateVersion} READY  ·  TAP TO INSTALL',
                                        maxLines: 1,
                                        overflow: TextOverflow.ellipsis,
                                        style: const TextStyle(
                                          color: RLTokens.textPrimary,
                                          fontSize: 11,
                                          fontWeight: FontWeight.w800,
                                          letterSpacing: 0.7,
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
                ),

                const SizedBox(height: 16),

                // Bottom-Anchored Asymmetric Stage
                Row(
                  crossAxisAlignment: CrossAxisAlignment.end,
                  children: [
                    // Left Stage: Hero + Identity & Play Controls
                    Expanded(
                      flex: 62,
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              Container(
                                width: 20,
                                height: 2,
                                decoration: BoxDecoration(
                                  color: RLTokens.accentGold,
                                  borderRadius: BorderRadius.circular(2),
                                ),
                              ),
                              const SizedBox(width: 10),
                              const Flexible(
                                child: Text(
                                  'SEASON 03  ·  CROSS-PLATFORM EDITION',
                                  maxLines: 1,
                                  overflow: TextOverflow.ellipsis,
                                  style: TextStyle(
                                    color: RLTokens.accentGold,
                                    fontSize: 11,
                                    fontWeight: FontWeight.w800,
                                    letterSpacing: 2.0,
                                  ),
                                ),
                              ),
                            ],
                          ),
                          const SizedBox(height: 8),
                          Text(
                            'REAL LIFE',
                            style: TextStyle(
                              fontSize: isCompact ? 32 : 42,
                              height: 0.94,
                              fontWeight: FontWeight.w900,
                              letterSpacing: -1.2,
                              color: RLTokens.textPrimary,
                            ),
                          ),
                          const SizedBox(height: 2),
                          Text(
                            'ROLEPLAY',
                            style: TextStyle(
                              fontSize: isCompact ? 16 : 19,
                              height: 1.15,
                              fontWeight: FontWeight.w700,
                              letterSpacing: 6.5,
                              color: RLTokens.textSecondary,
                            ),
                          ),
                          const SizedBox(height: 8),
                          Text(
                            '${st.serverName}  ·  ${st.gamemode}  ·  48 kHz Voice & Custom CEF',
                            maxLines: 2,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(
                              color: RLTokens.textSecondary,
                              fontSize: 12.5,
                              fontWeight: FontWeight.w500,
                              height: 1.4,
                            ),
                          ),

                          const SizedBox(height: 18),

                          // Responsive Action Row (never overflows on compact screens)
                          Wrap(
                            spacing: 10,
                            runSpacing: 10,
                            crossAxisAlignment: WrapCrossAlignment.end,
                            children: [
                              // Primary High-Contrast Launch CTA
                              ScaleTap(
                                onTap: (st.isSyncing ||
                                        st.isLaunching ||
                                        st.maintenance)
                                    ? null
                                    : (st.forceUpdate
                                        ? () => LauncherBridge.instance
                                            .downloadAndInstallUpdate()
                                        : _onPlayPressed),
                                semanticLabel: st.forceUpdate
                                    ? 'Update required before playing'
                                    : st.maintenance
                                        ? 'Server under maintenance'
                                        : st.isLaunching
                                            ? 'Launching game'
                                            : st.isSyncing
                                                ? 'Syncing game data'
                                                : 'Play Real Life Roleplay',
                                child: Container(
                                  height: 50,
                                  padding: const EdgeInsets.symmetric(
                                    horizontal: 26,
                                  ),
                                  decoration: BoxDecoration(
                                    color: (st.isSyncing ||
                                            st.isLaunching ||
                                            st.forceUpdate ||
                                            st.maintenance)
                                        ? const Color(0x66F4F5F7)
                                        : RLTokens.ctaSurface,
                                    borderRadius: BorderRadius.circular(
                                      RLTokens.radiusSm,
                                    ),
                                    border: Border.all(
                                      color: const Color(0x33FFFFFF),
                                      width: 1,
                                    ),
                                  ),
                                  child: Row(
                                    mainAxisSize: MainAxisSize.min,
                                    children: [
                                      Icon(
                                        st.forceUpdate
                                            ? Icons.system_update_rounded
                                            : st.maintenance
                                                ? Icons.lock_rounded
                                                : Icons.play_arrow_rounded,
                                        color: RLTokens.textOnLight,
                                        size: 22,
                                      ),
                                      const SizedBox(width: 6),
                                      Text(
                                        st.forceUpdate
                                            ? 'UPDATE REQUIRED'
                                            : st.maintenance
                                                ? 'MAINTENANCE'
                                                : st.isLaunching
                                                    ? 'LAUNCHING'
                                                    : st.isSyncing
                                                        ? 'SYNCING'
                                                        : 'PLAY NOW',
                                        style: const TextStyle(
                                          color: RLTokens.textOnLight,
                                          fontSize: 13.5,
                                          fontWeight: FontWeight.w900,
                                          letterSpacing: 1.2,
                                        ),
                                      ),
                                    ],
                                  ),
                                ),
                              ),

                              // Character Identity Input (Label strictly above input)
                              SizedBox(
                                width: isCompact ? 200 : 232,
                                child: Column(
                                  crossAxisAlignment: CrossAxisAlignment.start,
                                  mainAxisSize: MainAxisSize.min,
                                  children: [
                                    const Padding(
                                      padding: EdgeInsets.only(
                                        left: 2,
                                        bottom: 5,
                                      ),
                                      child: Text(
                                        'CHARACTER IDENTITY',
                                        style: TextStyle(
                                          color: RLTokens.textMuted,
                                          fontSize: 10,
                                          fontWeight: FontWeight.w800,
                                          letterSpacing: 1.2,
                                        ),
                                      ),
                                    ),
                                    SizedBox(
                                      height: 50,
                                      child: EditorialPanel(
                                        padding: const EdgeInsets.symmetric(
                                          horizontal: 12,
                                        ),
                                        borderRadius: RLTokens.radiusSm,
                                        borderColor: _nickError != null
                                            ? RLTokens.statusDanger
                                            : RLTokens.borderMedium,
                                        child: Row(
                                          children: [
                                            const Icon(
                                              Icons.badge_outlined,
                                              color: RLTokens.accentGold,
                                              size: 18,
                                            ),
                                            const SizedBox(width: 9),
                                            Expanded(
                                              child: TextField(
                                                controller: _nickCtrl,
                                                onChanged: (_) {
                                                  if (_nickError != null) {
                                                    setState(
                                                      () => _nickError = null,
                                                    );
                                                  }
                                                },
                                                onSubmitted: (_) =>
                                                    _onPlayPressed(),
                                                style: const TextStyle(
                                                  color: RLTokens.textPrimary,
                                                  fontSize: 13.5,
                                                  fontWeight: FontWeight.w700,
                                                ),
                                                decoration:
                                                    const InputDecoration(
                                                  hintText: 'Marcus_Vance',
                                                  hintStyle: TextStyle(
                                                    color: RLTokens.textMuted,
                                                    fontSize: 13,
                                                    fontWeight: FontWeight.w500,
                                                  ),
                                                  border: InputBorder.none,
                                                  isDense: true,
                                                  contentPadding:
                                                      EdgeInsets.zero,
                                                ),
                                              ),
                                            ),
                                          ],
                                        ),
                                      ),
                                    ),
                                  ],
                                ),
                              ),

                              // Data Integrity / Sync Control
                              ScaleTap(
                                onTap: st.isSyncing
                                    ? null
                                    : () => LauncherBridge.instance
                                        .syncGameData(),
                                semanticLabel: st.dataReady
                                    ? 'Game files verified, tap to re-check'
                                    : 'Sync game data',
                                child: SizedBox(
                                  height: 50,
                                  child: EditorialPanel(
                                    padding: const EdgeInsets.symmetric(
                                      horizontal: 15,
                                    ),
                                    borderRadius: RLTokens.radiusSm,
                                    borderColor: st.dataReady
                                        ? RLTokens.borderMedium
                                        : RLTokens.borderActive,
                                    child: Row(
                                      mainAxisSize: MainAxisSize.min,
                                      children: [
                                        Icon(
                                          st.dataReady
                                              ? Icons.verified_outlined
                                              : Icons.sync_rounded,
                                          color: st.dataReady
                                              ? RLTokens.statusOnline
                                              : RLTokens.accentGold,
                                          size: 17,
                                        ),
                                        const SizedBox(width: 7),
                                        Text(
                                          st.dataReady
                                              ? 'VERIFIED'
                                              : 'SYNC DATA',
                                          style: const TextStyle(
                                            color: RLTokens.textPrimary,
                                            fontSize: 11.5,
                                            fontWeight: FontWeight.w800,
                                            letterSpacing: 0.8,
                                          ),
                                        ),
                                      ],
                                    ),
                                  ),
                                ),
                              ),
                            ],
                          ),

                          if (_nickError != null) ...[
                            const SizedBox(height: 6),
                            Text(
                              _nickError!,
                              style: const TextStyle(
                                color: RLTokens.statusDanger,
                                fontSize: 11.5,
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                          ],

                          // Active Sync Progress OR Visible Error/Status Line
                          if (st.isSyncing) ...[
                            const SizedBox(height: 12),
                            Row(
                              children: [
                                Expanded(
                                  child: ClipRRect(
                                    borderRadius: BorderRadius.circular(3),
                                    child: LinearProgressIndicator(
                                      value: st.syncProgress.clamp(0.0, 1.0),
                                      minHeight: 4,
                                      backgroundColor: const Color(0x26FFFFFF),
                                      valueColor:
                                          const AlwaysStoppedAnimation<Color>(
                                        RLTokens.accentGold,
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
                                      fontFeatures: [
                                        FontFeature.tabularFigures(),
                                      ],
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
                    ),

                    // Right Hairline Telemetry Readout (Wide Desktop/Tablet Only)
                    if (isWide) ...[
                      const SizedBox(width: 24),
                      SizedBox(
                        width: 280,
                        child: _ServerTelemetryCard(state: st),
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
}

/// Minimal hairline-structured live server readout for wide desktop viewports.
class _ServerTelemetryCard extends StatelessWidget {
  final LauncherState state;

  const _ServerTelemetryCard({required this.state});

  @override
  Widget build(BuildContext context) {
    final ratio = state.maxPlayers > 0
        ? (state.onlinePlayers / state.maxPlayers).clamp(0.0, 1.0)
        : 0.0;

    return EditorialPanel(
      padding: const EdgeInsets.all(16),
      borderRadius: RLTokens.radiusMd,
      color: const Color(0xBA0D1018),
      borderColor: RLTokens.borderSubtle,
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        mainAxisSize: MainAxisSize.min,
        children: [
          Row(
            children: [
              const Text(
                'SERVER TELEMETRY',
                style: TextStyle(
                  color: RLTokens.textMuted,
                  fontSize: 10,
                  fontWeight: FontWeight.w800,
                  letterSpacing: 1.4,
                ),
              ),
              const Spacer(),
              LiveStatusDot(
                color: state.serverOnline
                    ? RLTokens.statusOnline
                    : RLTokens.accentGold,
                size: 6,
              ),
            ],
          ),
          const SizedBox(height: 10),
          Row(
            crossAxisAlignment: CrossAxisAlignment.baseline,
            textBaseline: TextBaseline.alphabetic,
            children: [
              Text(
                '${state.onlinePlayers}',
                style: const TextStyle(
                  color: RLTokens.textPrimary,
                  fontSize: 26,
                  fontWeight: FontWeight.w900,
                  fontFeatures: [FontFeature.tabularFigures()],
                ),
              ),
              Text(
                ' / ${state.maxPlayers} PLAYERS',
                style: const TextStyle(
                  color: RLTokens.textMuted,
                  fontSize: 11,
                  fontWeight: FontWeight.w700,
                  letterSpacing: 0.8,
                  fontFeatures: [FontFeature.tabularFigures()],
                ),
              ),
            ],
          ),
          const SizedBox(height: 8),
          ClipRRect(
            borderRadius: BorderRadius.circular(2),
            child: LinearProgressIndicator(
              value: ratio,
              minHeight: 3,
              backgroundColor: const Color(0x1FFFFFFF),
              valueColor: AlwaysStoppedAnimation<Color>(
                state.serverOnline ? RLTokens.statusOnline : RLTokens.accentGold,
              ),
            ),
          ),
          const SizedBox(height: 12),
          const Divider(height: 1, color: RLTokens.borderSubtle),
          const SizedBox(height: 10),
          _TelemetryRow(
            label: 'Endpoint',
            value: '${state.serverHost}:${state.serverPort}',
          ),
          const SizedBox(height: 6),
          _TelemetryRow(
            label: 'Latency',
            value: state.serverOnline ? '${state.pingMs} ms' : 'Standby',
            valueColor: state.serverOnline
                ? RLTokens.statusOnline
                : RLTokens.textSecondary,
          ),
          const SizedBox(height: 6),
          _TelemetryRow(
            label: 'Voice Chat',
            value: state.voiceEnabled ? '48 kHz Opus' : 'Muted',
            valueColor: state.voiceEnabled
                ? RLTokens.textPrimary
                : RLTokens.textMuted,
          ),
        ],
      ),
    );
  }
}

class _TelemetryRow extends StatelessWidget {
  final String label;
  final String value;
  final Color? valueColor;

  const _TelemetryRow({
    required this.label,
    required this.value,
    this.valueColor,
  });

  @override
  Widget build(BuildContext context) {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Text(
          label,
          style: const TextStyle(
            color: RLTokens.textMuted,
            fontSize: 11.5,
            fontWeight: FontWeight.w600,
          ),
        ),
        const SizedBox(width: 8),
        Flexible(
          child: Text(
            value,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: TextStyle(
              color: valueColor ?? RLTokens.textPrimary,
              fontSize: 11.5,
              fontWeight: FontWeight.w700,
              fontFeatures: const [FontFeature.tabularFigures()],
            ),
          ),
        ),
      ],
    );
  }
}
