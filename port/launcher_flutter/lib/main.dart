import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import 'bridge/launcher_bridge.dart';
import 'screens/crash_log_tab.dart';
import 'screens/play_tab.dart';
import 'screens/settings_tab.dart';
import 'screens/shop_tab.dart';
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
  const RealLifeLauncherApp({super.key});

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
      home: const LauncherShell(),
    );
  }
}

class LauncherShell extends StatefulWidget {
  const LauncherShell({super.key});

  @override
  State<LauncherShell> createState() => _LauncherShellState();
}

class _LauncherShellState extends State<LauncherShell> {
  int _tabIndex = 0;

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
                  Color(0xE60A0B0F),
                  Color(0x990A0B0F),
                  Color(0x1F0A0B0F),
                ],
                stops: [0.0, 0.50, 1.0],
              ),
            ),
          ),
          const DecoratedBox(
            decoration: BoxDecoration(
              gradient: LinearGradient(
                begin: Alignment.topCenter,
                end: Alignment.bottomCenter,
                colors: [
                  Color(0x800A0B0F),
                  Color(0x000A0B0F),
                  Color(0xE00A0B0F),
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
                  const RailNavItem(label: 'PLAY', icon: Icons.play_arrow_rounded),
                  const RailNavItem(label: 'STORE', icon: Icons.storefront_rounded),
                  const RailNavItem(label: 'CONFIG', icon: Icons.tune_rounded),
                  RailNavItem(
                    label: 'LOGS',
                    icon: Icons.bug_report_rounded,
                    hasAlertDot: st.hasCrashLog,
                  ),
                ];

                return Row(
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
                            padding: const EdgeInsets.fromLTRB(24, 12, 24, 0),
                            child: Row(
                              children: [
                                ScaleTap(
                                  onTap: () => LauncherBridge.instance.queryServerStatus(),
                                  semanticLabel: 'Refresh server status',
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
                                        Text(
                                          st.serverOnline
                                              ? 'ONLINE  ·  ${st.onlinePlayers}/${st.maxPlayers}  ·  ${st.pingMs} MS'
                                              : 'READY  ·  ${st.serverHost}:${st.serverPort}',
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
                                      ],
                                    ),
                                  ),
                                ),
                                const Spacer(),
                                Container(
                                  padding: const EdgeInsets.symmetric(
                                    horizontal: 10,
                                    vertical: 6,
                                  ),
                                  decoration: BoxDecoration(
                                    color: const Color(0x660A0B0F),
                                    borderRadius: BorderRadius.circular(RLTokens.radiusPill),
                                    border: Border.all(color: RLTokens.borderSubtle),
                                  ),
                                  child: Text(
                                    '${st.platform.toUpperCase()}  ·  v${st.appVersion}',
                                    style: const TextStyle(
                                      color: RLTokens.textMuted,
                                      fontSize: 10.5,
                                      fontWeight: FontWeight.w700,
                                      letterSpacing: 1.0,
                                      fontFeatures: [FontFeature.tabularFigures()],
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
                                  begin: const Offset(0, 0.025),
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
                );
              },
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildTab(LauncherState st) {
    switch (_tabIndex) {
      case 1:
        return const ShopTab();
      case 2:
        return SettingsTab(state: st);
      case 3:
        return const CrashLogTab();
      case 0:
      default:
        return PlayTab(
          state: st,
          onOpenCrashLog: () => setState(() => _tabIndex = 3),
        );
    }
  }
}
