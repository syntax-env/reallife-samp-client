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
          primary: RLTokens.accentGold,
          secondary: RLTokens.ctaSurface,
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

    await Future<void>.delayed(const Duration(milliseconds: 260));
    if (!mounted) return;
    setState(() {
      _bootProgress = 0.62;
      _bootStatus = 'Checking game data & server status...';
    });

    await Future.wait<void>([
      initDone.future,
      Future<void>.delayed(const Duration(milliseconds: 480)),
    ]);
    _bootTimeout?.cancel();
    if (!mounted) return;
    setState(() {
      _bootProgress = 1.0;
      _bootStatus = 'Ready to enter Los Santos';
    });
    await Future<void>.delayed(const Duration(milliseconds: 180));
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
          // Isolated Ken Burns cinematic backdrop (zero parent rebuilds)
          const AmbientBackdrop(
            assetPath: 'assets/images/bg_launcher_cinematic.jpg',
          ),

          // Directional editorial vignette: legible left stage, open right artwork
          const DecoratedBox(
            decoration: BoxDecoration(
              gradient: LinearGradient(
                begin: Alignment.centerLeft,
                end: Alignment.centerRight,
                colors: [
                  Color(0xEB0A0B0F),
                  Color(0xA60A0B0F),
                  Color(0x280A0B0F),
                ],
                stops: [0.0, 0.52, 1.0],
              ),
            ),
          ),
          const DecoratedBox(
            decoration: BoxDecoration(
              gradient: LinearGradient(
                begin: Alignment.topCenter,
                end: Alignment.bottomCenter,
                colors: [
                  Color(0x8A0A0B0F),
                  Color(0x000A0B0F),
                  Color(0xE60A0B0F),
                ],
                stops: [0.0, 0.42, 1.0],
              ),
            ),
          ),

          // Main Console Shell: Left Vertical Rail + Right Editorial Stage
          SafeArea(
            child: ValueListenableBuilder<LauncherState>(
              valueListenable: LauncherBridge.instance.state,
              builder: (context, st, _) {
                final railItems = [
                  const RailNavItem(
                    label: 'PLAY',
                    icon: Icons.play_arrow_rounded,
                  ),
                  const RailNavItem(
                    label: 'CONFIG',
                    icon: Icons.tune_rounded,
                  ),
                  RailNavItem(
                    label: 'LOGS',
                    icon: Icons.bug_report_rounded,
                    hasAlertDot: st.hasCrashLog,
                  ),
                ];

                return Stack(
                  fit: StackFit.expand,
                  children: [
                    Row(
                      children: [
                        ConsoleSidebarRail(
                          selectedIndex: _tabIndex,
                          onSelected: (i) => setState(() => _tabIndex = i),
                          items: railItems,
                          onDiscordTap: () => LauncherBridge.instance
                              .openUrl('https://discord.gg/realliferoleplay'),
                        ),

                        Expanded(
                          child: Column(
                            children: [
                              // Top Refractive Telemetry Strip
                              Padding(
                                padding: const EdgeInsets.fromLTRB(
                                  24,
                                  12,
                                  24,
                                  0,
                                ),
                                child: Row(
                                  children: [
                                    Flexible(
                                      child: ScaleTap(
                                        onTap: () => LauncherBridge.instance
                                            .queryServerStatus(),
                                        semanticLabel: 'Refresh server status',
                                        focusBorderRadius: RLTokens.radiusPill,
                                        child: EditorialPanel(
                                          padding: const EdgeInsets.symmetric(
                                            horizontal: 12,
                                            vertical: 7,
                                          ),
                                          borderRadius: RLTokens.radiusPill,
                                          color: RLTokens.surfaceCard,
                                          borderColor: RLTokens.borderSubtle,
                                          child: Row(
                                            mainAxisSize: MainAxisSize.min,
                                            children: [
                                              LiveStatusDot(
                                                color: st.serverOnline
                                                    ? RLTokens.statusOnline
                                                    : RLTokens.accentGold,
                                                size: 7,
                                              ),
                                              const SizedBox(width: 7),
                                              Flexible(
                                                child: Text(
                                                  st.serverOnline
                                                      ? 'ONLINE  ·  ${st.onlinePlayers}/${st.maxPlayers}  ·  ${st.pingMs} MS'
                                                      : 'READY  ·  ${st.serverHost}:${st.serverPort}',
                                                  maxLines: 1,
                                                  overflow:
                                                      TextOverflow.ellipsis,
                                                  style: const TextStyle(
                                                    color: RLTokens.textPrimary,
                                                    fontSize: 11,
                                                    fontWeight: FontWeight.w700,
                                                    letterSpacing: 0.9,
                                                    fontFeatures: [
                                                      FontFeature.tabularFigures(),
                                                    ],
                                                  ),
                                                ),
                                              ),
                                            ],
                                          ),
                                        ),
                                      ),
                                    ),
                                    const SizedBox(width: 10),
                                    ScaleTap(
                                      onTap: () => LauncherBridge.instance
                                          .checkForUpdates(),
                                      semanticLabel: 'Check for launcher updates',
                                      focusBorderRadius: RLTokens.radiusPill,
                                      child: Container(
                                        padding: const EdgeInsets.symmetric(
                                          horizontal: 10,
                                          vertical: 6,
                                        ),
                                        decoration: BoxDecoration(
                                          color: const Color(0x660A0B0F),
                                          borderRadius: BorderRadius.circular(
                                            RLTokens.radiusPill,
                                          ),
                                          border: Border.all(
                                            color: RLTokens.borderSubtle,
                                          ),
                                        ),
                                        child: Text(
                                          '${st.platform.toUpperCase()}  ·  v${st.appVersion}',
                                          style: const TextStyle(
                                            color: RLTokens.textMuted,
                                            fontSize: 10.5,
                                            fontWeight: FontWeight.w700,
                                            letterSpacing: 1.0,
                                            fontFeatures: [
                                              FontFeature.tabularFigures(),
                                            ],
                                          ),
                                        ),
                                      ),
                                    ),
                                  ],
                                ),
                              ),

                              // Active Tab with Shared-Axis Transition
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
                                      begin: const Offset(0, 0.02),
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

          // Boot Splash / Loading Screen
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
