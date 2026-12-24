import 'dart:async';
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import 'bridge/launcher_bridge.dart';
import 'screens/crash_log_tab.dart';
import 'screens/play_tab.dart';
import 'screens/settings_tab.dart';
import 'theme/rl_tokens.dart';
import 'widgets/glass_widgets.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setEnabledSystemUIMode(SystemUiMode.immersiveSticky);
  SystemChrome.setPreferredOrientations(const [
    DeviceOrientation.landscapeLeft,
    DeviceOrientation.landscapeRight,
  ]);
  LauncherBridge.instance.initialize();
  runApp(const RealLifeLauncherApp());
}

class RealLifeLauncherApp extends StatelessWidget {
  final bool skipBootSplash;

  const RealLifeLauncherApp({super.key, this.skipBootSplash = false});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Real Life Roleplay',
      debugShowCheckedModeBanner: false,
      theme: ThemeData.dark().copyWith(
        scaffoldBackgroundColor: RLTokens.bgBase,
        colorScheme: const ColorScheme.dark(
          primary: RLTokens.accent,
          secondary: RLTokens.crownGold,
          surface: RLTokens.bgElevated,
        ),
      ),
      home: LauncherShell(skipBootSplash: skipBootSplash),
    );
  }
}

class LauncherShell extends StatefulWidget {
  final bool skipBootSplash;

  const LauncherShell({super.key, this.skipBootSplash = false});

  @override
  State<LauncherShell> createState() => _LauncherShellState();
}

class _LauncherShellState extends State<LauncherShell> {
  int _tabIndex = 0;
  late bool _booting;
  double _bootProgress = 0.25;
  String _bootStatus = 'Initializing client modules...';
  Timer? _bootTimeout;

  @override
  void initState() {
    super.initState();
    _booting = !widget.skipBootSplash;
    if (_booting) {
      _runBootSequence();
    }
  }

  @override
  void dispose() {
    _bootTimeout?.cancel();
    super.dispose();
  }

  Future<void> _runBootSequence() async {
    final initDone = Completer<void>();
    _bootTimeout = Timer(const Duration(seconds: 4), () {
      if (!initDone.isCompleted) initDone.complete();
    });
    LauncherBridge.instance.ready.whenComplete(() {
      _bootTimeout?.cancel();
      if (!initDone.isCompleted) initDone.complete();
    });

    await Future<void>.delayed(const Duration(milliseconds: 240));
    if (!mounted) return;
    setState(() {
      _bootProgress = 0.65;
      _bootStatus = 'Verifying game data & server telemetry...';
    });

    await Future.wait<void>([
      initDone.future,
      Future<void>.delayed(const Duration(milliseconds: 460)),
    ]);
    _bootTimeout?.cancel();
    if (!mounted) return;
    setState(() {
      _bootProgress = 1.0;
      _bootStatus = 'Ready to enter Los Santos';
    });
    await Future<void>.delayed(const Duration(milliseconds: 160));
    if (!mounted) return;
    setState(() => _booting = false);
  }

  @override
  Widget build(BuildContext context) {
    final reducedMotion = MediaQuery.disableAnimationsOf(context);

    return Scaffold(
      resizeToAvoidBottomInset: false,
      body: Stack(
        fit: StackFit.expand,
        children: [
          // Full-bleed cinematic backdrop (isolated animation)
          const AmbientBackdrop(
            assetPath: 'assets/images/bg_launcher_cinematic.jpg',
          ),

          // Clean directional midnight-slate scrim: open sky top-right, crisp contrast bottom-left
          const DecoratedBox(
            decoration: BoxDecoration(
              gradient: LinearGradient(
                begin: Alignment.topRight,
                end: Alignment.bottomLeft,
                colors: [
                  Color(0x330B0E14),
                  Color(0xA60B0E14),
                  Color(0xF00B0E14),
                ],
                stops: [0.0, 0.55, 1.0],
              ),
            ),
          ),
          const DecoratedBox(
            decoration: BoxDecoration(
              gradient: LinearGradient(
                begin: Alignment.topCenter,
                end: Alignment.bottomCenter,
                colors: [
                  Color(0x990B0E14),
                  Color(0x000B0E14),
                  Color(0xEB0B0E14),
                ],
                stops: [0.0, 0.36, 1.0],
              ),
            ),
          ),

          // Main Shell: Floating Top Command Bar + Full-Width Stage
          SafeArea(
            child: ValueListenableBuilder<LauncherState>(
              valueListenable: LauncherBridge.instance.state,
              builder: (context, st, _) {
                final navItems = [
                  const TopNavItem(
                    label: 'PLAY',
                    icon: Icons.play_arrow_rounded,
                  ),
                  const TopNavItem(
                    label: 'SETTINGS',
                    icon: Icons.tune_rounded,
                  ),
                  TopNavItem(
                    label: 'LOGS',
                    icon: Icons.terminal_rounded,
                    hasAlertDot: st.hasCrashLog,
                  ),
                ];

                final statusLabel = st.serverOnline
                    ? '${st.onlinePlayers}/${st.maxPlayers}  ·  ${st.pingMs} ms'
                    : '${st.serverHost}:${st.serverPort}';

                return Stack(
                  fit: StackFit.expand,
                  children: [
                    Column(
                      children: [
                        TopCommandBar(
                          selectedIndex: _tabIndex,
                          onSelected: (i) => setState(() => _tabIndex = i),
                          items: navItems,
                          serverOnline: st.serverOnline,
                          statusLabel: statusLabel,
                          versionLabel:
                              '${st.platform.toUpperCase()}  ·  v${st.appVersion}',
                          onRefreshStatus: () =>
                              LauncherBridge.instance.queryServerStatus(),
                          onCheckUpdate: () =>
                              LauncherBridge.instance.checkForUpdates(),
                          onDiscordTap: () => LauncherBridge.instance
                              .openUrl('https://discord.gg/realliferoleplay'),
                        ),

                        Expanded(
                          child: AnimatedSwitcher(
                            duration: reducedMotion
                                ? Duration.zero
                                : RLTokens.smooth,
                            switchInCurve: RLTokens.easeOut,
                            switchOutCurve: Curves.easeIn,
                            transitionBuilder: (child, animation) {
                              if (reducedMotion) return child;
                              final slide = Tween<Offset>(
                                begin: const Offset(0, 0.018),
                                end: Offset.zero,
                              ).animate(animation);
                              return FadeTransition(
                                opacity: animation,
                                child: SlideTransition(
                                  position: slide,
                                  child: child,
                                ),
                              );
                            },
                            child: KeyedSubtree(
                              key: ValueKey<int>(_tabIndex),
                              child: _buildTab(st),
                            ),
                          ),
                        ),
                      ],
                    ),

                    // Play / Game Launch Loading Screen
                    AnimatedSwitcher(
                      duration: reducedMotion ? Duration.zero : RLTokens.smooth,
                      child: st.isLaunching
                          ? LauncherLoadingOverlay(
                              key: const ValueKey<String>('launch-overlay'),
                              eyebrow: 'REAL LIFE ROLEPLAY',
                              title: 'LAUNCHING CLIENT',
                              subtitle: st.syncStatus.isNotEmpty
                                  ? st.syncStatus
                                  : 'Connecting as ${st.nickname}...',
                              onCancel: () => LauncherBridge.instance
                                  .dismissLaunchOverlay(),
                            )
                          : const SizedBox.shrink(),
                    ),
                  ],
                );
              },
            ),
          ),

          // Boot Loading Screen
          AnimatedSwitcher(
            duration: reducedMotion ? Duration.zero : RLTokens.standard,
            child: _booting
                ? LauncherLoadingOverlay(
                    key: const ValueKey<String>('boot-overlay'),
                    eyebrow: 'HOOKLESS CROSS-PLATFORM CLIENT',
                    title: 'REAL LIFE ROLEPLAY',
                    subtitle: _bootStatus,
                    progress: _bootProgress,
                  )
                : const SizedBox.shrink(),
          ),
        ],
      ),
    );
  }

  Widget _buildTab(LauncherState st) {
    switch (_tabIndex) {
      case 1:
        return SettingsTab(state: st);
      case 2:
        return const CrashLogTab();
      case 0:
      default:
        return PlayTab(
          state: st,
          onOpenCrashLog: () => setState(() => _tabIndex = 2),
        );
    }
  }
}
