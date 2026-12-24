import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import '../bridge/launcher_bridge.dart';
import '../theme/rl_tokens.dart';
import '../widgets/glass_widgets.dart';

/// Dedicated Console Crash Log View with skeleton shimmer loading & clean empty state.
class CrashLogTab extends StatefulWidget {
  const CrashLogTab({super.key});

  @override
  State<CrashLogTab> createState() => _CrashLogTabState();
}

class _CrashLogTabState extends State<CrashLogTab> {
  String _logText = '';
  bool _loading = true;
  bool _copied = false;

  @override
  void initState() {
    super.initState();
    _loadLog();
  }

  Future<void> _loadLog() async {
    setState(() => _loading = true);
    final log = await LauncherBridge.instance.getCrashLog();
    if (!mounted) return;
    setState(() {
      _logText = log;
      _loading = false;
    });
  }

  Future<void> _copyLog() async {
    if (_logText.trim().isEmpty) return;
    await Clipboard.setData(ClipboardData(text: _logText));
    if (!mounted) return;
    setState(() => _copied = true);
    Future<void>.delayed(const Duration(seconds: 2), () {
      if (mounted) setState(() => _copied = false);
    });
  }

  Future<void> _clearLog() async {
    await LauncherBridge.instance.clearCrashLog();
    if (!mounted) return;
    setState(() {
      _logText = '';
      _copied = false;
    });
  }

  @override
  Widget build(BuildContext context) {
    final hasLog = _logText.trim().isNotEmpty;
    final lineCount = hasLog ? _logText.trim().split('\n').length : 0;

    return Padding(
      padding: const EdgeInsets.fromLTRB(24, 12, 24, 20),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          // Responsive Editorial Section Header + 44px Action Controls
          Wrap(
            alignment: WrapAlignment.spaceBetween,
            crossAxisAlignment: WrapCrossAlignment.center,
            spacing: 12,
            runSpacing: 8,
            children: [
              Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    hasLog
                        ? 'DIAGNOSTICS  ·  $lineCount LINES'
                        : 'DIAGNOSTICS',
                    style: const TextStyle(
                      color: RLTokens.accentGold,
                      fontSize: 10.5,
                      fontWeight: FontWeight.w800,
                      letterSpacing: 1.8,
                      fontFeatures: [FontFeature.tabularFigures()],
                    ),
                  ),
                  const SizedBox(height: 2),
                  const Text(
                    'CRASH LOGS',
                    style: TextStyle(
                      color: RLTokens.textPrimary,
                      fontSize: 21,
                      fontWeight: FontWeight.w900,
                      letterSpacing: -0.3,
                    ),
                  ),
                ],
              ),
              Wrap(
                spacing: 8,
                runSpacing: 8,
                children: [
                  ScaleTap(
                    onTap: _loadLog,
                    semanticLabel: 'Refresh crash logs',
                    child: SizedBox(
                      height: RLTokens.minTouchTarget,
                      child: EditorialPanel(
                        padding: const EdgeInsets.symmetric(horizontal: 14),
                        borderRadius: RLTokens.radiusSm,
                        child: Row(
                          mainAxisSize: MainAxisSize.min,
                          children: const [
                            Icon(
                              Icons.refresh_rounded,
                              color: RLTokens.textSecondary,
                              size: 16,
                            ),
                            SizedBox(width: 6),
                            Text(
                              'REFRESH',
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
                  ScaleTap(
                    onTap: hasLog ? _clearLog : null,
                    semanticLabel: 'Clear crash logs',
                    child: SizedBox(
                      height: RLTokens.minTouchTarget,
                      child: EditorialPanel(
                        padding: const EdgeInsets.symmetric(horizontal: 14),
                        borderRadius: RLTokens.radiusSm,
                        color: hasLog
                            ? RLTokens.statusDangerSoft
                            : RLTokens.surfaceCard,
                        borderColor: hasLog
                            ? RLTokens.statusDanger.withValues(alpha: 0.5)
                            : RLTokens.borderSubtle,
                        child: Center(
                          child: Text(
                            'CLEAR',
                            style: TextStyle(
                              color: hasLog
                                  ? RLTokens.statusDanger
                                  : RLTokens.textMuted,
                              fontSize: 11,
                              fontWeight: FontWeight.w800,
                              letterSpacing: 0.7,
                            ),
                          ),
                        ),
                      ),
                    ),
                  ),
                  ScaleTap(
                    onTap: hasLog ? _copyLog : null,
                    semanticLabel: 'Copy crash log to clipboard',
                    child: Container(
                      height: RLTokens.minTouchTarget,
                      padding: const EdgeInsets.symmetric(horizontal: 16),
                      decoration: BoxDecoration(
                        color: hasLog
                            ? (_copied
                                ? RLTokens.statusOnline
                                : RLTokens.ctaSurface)
                            : const Color(0x26FFFFFF),
                        borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                      ),
                      child: Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          Icon(
                            _copied ? Icons.check_rounded : Icons.copy_rounded,
                            size: 15,
                            color: hasLog
                                ? RLTokens.textOnLight
                                : RLTokens.textMuted,
                          ),
                          const SizedBox(width: 6),
                          Text(
                            _copied ? 'COPIED' : 'COPY LOG',
                            style: TextStyle(
                              color: hasLog
                                  ? RLTokens.textOnLight
                                  : RLTokens.textMuted,
                              fontSize: 11,
                              fontWeight: FontWeight.w900,
                              letterSpacing: 0.7,
                            ),
                          ),
                        ],
                      ),
                    ),
                  ),
                ],
              ),
            ],
          ),
          const SizedBox(height: 12),

          // Terminal Log Viewport
          Expanded(
            child: EditorialPanel(
              padding: const EdgeInsets.all(16),
              borderRadius: RLTokens.radiusMd,
              color: const Color(0xDF07080C),
              borderColor: hasLog
                  ? RLTokens.statusDanger.withValues(alpha: 0.45)
                  : RLTokens.borderSubtle,
              child: _loading
                  ? Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      mainAxisAlignment: MainAxisAlignment.center,
                      children: const [
                        SkeletonShimmer(height: 12, width: 220),
                        SizedBox(height: 10),
                        SkeletonShimmer(height: 12, width: 380),
                        SizedBox(height: 10),
                        SkeletonShimmer(height: 12, width: 310),
                        SizedBox(height: 10),
                        SkeletonShimmer(height: 12, width: 260),
                      ],
                    )
                  : !hasLog
                      ? Center(
                          child: Column(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              Container(
                                width: 46,
                                height: 46,
                                decoration: BoxDecoration(
                                  color: RLTokens.statusOnlineSoft,
                                  borderRadius: BorderRadius.circular(12),
                                  border: Border.all(
                                    color: RLTokens.statusOnline
                                        .withValues(alpha: 0.4),
                                  ),
                                ),
                                alignment: Alignment.center,
                                child: const Icon(
                                  Icons.verified_user_outlined,
                                  color: RLTokens.statusOnline,
                                  size: 24,
                                ),
                              ),
                              const SizedBox(height: 10),
                              const Text(
                                'NO CRASH LOGS RECORDED',
                                style: TextStyle(
                                  color: RLTokens.textPrimary,
                                  fontSize: 13,
                                  fontWeight: FontWeight.w800,
                                  letterSpacing: 1.0,
                                ),
                              ),
                              const SizedBox(height: 4),
                              const Text(
                                'Recent sessions exited cleanly. Crash reports will appear here automatically.',
                                textAlign: TextAlign.center,
                                style: TextStyle(
                                  color: RLTokens.textMuted,
                                  fontSize: 12,
                                  height: 1.4,
                                ),
                              ),
                            ],
                          ),
                        )
                      : SingleChildScrollView(
                          child: SelectableText(
                            _logText,
                            style: const TextStyle(
                              color: Color(0xFFE2E8F0),
                              fontFamily: 'monospace',
                              fontSize: 11.5,
                              height: 1.5,
                            ),
                          ),
                        ),
            ),
          ),
        ],
      ),
    );
  }
}
