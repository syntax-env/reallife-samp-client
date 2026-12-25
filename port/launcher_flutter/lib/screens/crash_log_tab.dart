import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import '../bridge/launcher_bridge.dart';
import '../theme/rl_tokens.dart';
import '../widgets/glass_widgets.dart';

/// Clean Diagnostics Console with skeleton shimmer loading & calm empty state.
class CrashLogTab extends StatefulWidget {
  const CrashLogTab({super.key});

  @override
  State<CrashLogTab> createState() => _CrashLogTabState();
}

class _CrashLogTabState extends State<CrashLogTab> {
  String _logText = '';
  bool _loading = true;
  bool _copied = false;
  bool _shared = false;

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

  Future<void> _shareLogTxt() async {
    if (_logText.trim().isEmpty) return;
    final ok = await LauncherBridge.instance.shareCrashLogAsTxt(
      logText: _logText,
    );
    if (!mounted || !ok) return;
    setState(() => _shared = true);
    Future<void>.delayed(const Duration(seconds: 2), () {
      if (mounted) setState(() => _shared = false);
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

    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: RLTokens.maxContentWidth),
        child: Padding(
          padding: const EdgeInsets.fromLTRB(24, 16, 24, 22),
          child: GlassSurface(
            elevated: true,
            padding: const EdgeInsets.all(18),
            borderRadius: RLTokens.radiusMd,
            color: RLTokens.surfaceElevated,
            borderColor: hasLog
                ? RLTokens.statusDanger.withValues(alpha: 0.45)
                : RLTokens.borderSubtle,
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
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
                            color: RLTokens.accent,
                            fontSize: 10.5,
                            fontWeight: FontWeight.w800,
                            letterSpacing: 1.6,
                            fontFeatures: [FontFeature.tabularFigures()],
                          ),
                        ),
                        const SizedBox(height: 2),
                        const Text(
                          'CRASH LOGS',
                          style: TextStyle(
                            color: RLTokens.textPrimary,
                            fontSize: 19,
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
                          child: Container(
                            height: 38,
                            padding: const EdgeInsets.symmetric(horizontal: 12),
                            decoration: BoxDecoration(
                              color: Colors.transparent,
                              borderRadius: BorderRadius.circular(
                                RLTokens.radiusSm,
                              ),
                              border: Border.all(color: RLTokens.borderMedium),
                            ),
                            child: Row(
                              mainAxisSize: MainAxisSize.min,
                              children: const [
                                Icon(
                                  Icons.refresh_rounded,
                                  color: RLTokens.textSecondary,
                                  size: 15,
                                ),
                                SizedBox(width: 6),
                                Text(
                                  'REFRESH',
                                  style: TextStyle(
                                    color: RLTokens.textPrimary,
                                    fontSize: 11,
                                    fontWeight: FontWeight.w800,
                                    letterSpacing: 0.6,
                                  ),
                                ),
                              ],
                            ),
                          ),
                        ),
                        ScaleTap(
                          onTap: hasLog ? _clearLog : null,
                          semanticLabel: 'Clear crash logs',
                          child: Container(
                            height: 38,
                            padding: const EdgeInsets.symmetric(horizontal: 12),
                            decoration: BoxDecoration(
                              color: hasLog
                                  ? RLTokens.statusDangerSoft
                                  : Colors.transparent,
                              borderRadius: BorderRadius.circular(
                                RLTokens.radiusSm,
                              ),
                              border: Border.all(
                                color: hasLog
                                    ? RLTokens.statusDanger.withValues(
                                        alpha: 0.5,
                                      )
                                    : RLTokens.borderSubtle,
                              ),
                            ),
                            alignment: Alignment.center,
                            child: Text(
                              'CLEAR',
                              style: TextStyle(
                                color: hasLog
                                    ? RLTokens.statusDanger
                                    : RLTokens.textMuted,
                                fontSize: 11,
                                fontWeight: FontWeight.w800,
                                letterSpacing: 0.6,
                              ),
                            ),
                          ),
                        ),
                        ScaleTap(
                          onTap: hasLog ? _shareLogTxt : null,
                          semanticLabel: 'Share crash log as txt to Telegram or Discord',
                          child: Container(
                            height: 38,
                            padding: const EdgeInsets.symmetric(horizontal: 14),
                            decoration: BoxDecoration(
                              color: hasLog
                                  ? (_shared
                                      ? RLTokens.statusOnline
                                      : const Color(0xFF2B6CB0))
                                  : const Color(0x1CFFFFFF),
                              borderRadius: BorderRadius.circular(
                                RLTokens.radiusSm,
                              ),
                            ),
                            child: Row(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                Icon(
                                  _shared
                                      ? Icons.check_rounded
                                      : Icons.ios_share_rounded,
                                  size: 14,
                                  color: hasLog
                                      ? Colors.white
                                      : RLTokens.textMuted,
                                ),
                                const SizedBox(width: 6),
                                Text(
                                  _shared ? 'SHARED .TXT' : 'SHARE .TXT',
                                  style: TextStyle(
                                    color: hasLog
                                        ? Colors.white
                                        : RLTokens.textMuted,
                                    fontSize: 11,
                                    fontWeight: FontWeight.w900,
                                    letterSpacing: 0.6,
                                  ),
                                ),
                              ],
                            ),
                          ),
                        ),
                        ScaleTap(
                          onTap: hasLog ? _copyLog : null,
                          semanticLabel: 'Copy crash log to clipboard',
                          child: Container(
                            height: 38,
                            padding: const EdgeInsets.symmetric(horizontal: 14),
                            decoration: BoxDecoration(
                              color: hasLog
                                  ? (_copied
                                      ? RLTokens.statusOnline
                                      : RLTokens.accent)
                                  : const Color(0x1CFFFFFF),
                              borderRadius: BorderRadius.circular(
                                RLTokens.radiusSm,
                              ),
                            ),
                            child: Row(
                              mainAxisSize: MainAxisSize.min,
                              children: [
                                Icon(
                                  _copied
                                      ? Icons.check_rounded
                                      : Icons.copy_rounded,
                                  size: 14,
                                  color: hasLog
                                      ? RLTokens.textOnAccent
                                      : RLTokens.textMuted,
                                ),
                                const SizedBox(width: 6),
                                Text(
                                  _copied ? 'COPIED' : 'COPY LOG',
                                  style: TextStyle(
                                    color: hasLog
                                        ? RLTokens.textOnAccent
                                        : RLTokens.textMuted,
                                    fontSize: 11,
                                    fontWeight: FontWeight.w900,
                                    letterSpacing: 0.6,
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
                const SizedBox(height: 14),
                const Divider(height: 1, color: RLTokens.borderSubtle),
                const SizedBox(height: 14),

                Expanded(
                  child: Container(
                    padding: const EdgeInsets.all(14),
                    decoration: BoxDecoration(
                      color: RLTokens.surfaceInset,
                      borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                      border: Border.all(color: RLTokens.borderSubtle),
                    ),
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
                                      width: 44,
                                      height: 44,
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
                                        size: 22,
                                      ),
                                    ),
                                    const SizedBox(height: 10),
                                    const Text(
                                      'NO CRASH LOGS RECORDED',
                                      style: TextStyle(
                                        color: RLTokens.textPrimary,
                                        fontSize: 13,
                                        fontWeight: FontWeight.w800,
                                        letterSpacing: 0.9,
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
          ),
        ),
      ),
    );
  }
}
