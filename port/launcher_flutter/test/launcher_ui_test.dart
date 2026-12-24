import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:launcher_flutter/bridge/launcher_bridge.dart';
import 'package:launcher_flutter/main.dart';

void main() {
  testWidgets('boot loading screen, top-bar nav, and play loading overlay',
      (tester) async {
    tester.view.physicalSize = const Size(1280, 720);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);

    LauncherBridge.instance.state.value = const LauncherState(
      platform: 'Windows PC',
      nickname: 'Marcus_Vance',
      serverOnline: true,
      onlinePlayers: 142,
      maxPlayers: 500,
      pingMs: 24,
      dataReady: true,
    );

    await tester.pumpWidget(const RealLifeLauncherApp());

    // 1. Boot loading screen is visible immediately on startup
    expect(find.text('HOOKLESS CROSS-PLATFORM CLIENT'), findsOneWidget);

    // Advance past boot sequence timers
    await tester.pump(const Duration(milliseconds: 1200));
    await tester.pump(const Duration(milliseconds: 400));

    // 2. Main shell visible with top-bar nav and no Store tab
    expect(find.text('PLAY'), findsOneWidget);
    expect(find.text('SETTINGS'), findsOneWidget);
    expect(find.text('LOGS'), findsOneWidget);
    expect(find.text('STORE'), findsNothing);
    expect(find.text('PLAY NOW'), findsOneWidget);

    // 3. Launch loading overlay activates and dismisses cleanly
    LauncherBridge.instance.state.value =
        LauncherBridge.instance.state.value.copyWith(isLaunching: true);
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('LAUNCHING CLIENT'), findsOneWidget);

    LauncherBridge.instance.dismissLaunchOverlay();
    await tester.pump();
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('LAUNCHING CLIENT'), findsNothing);
  });

  testWidgets('compact viewport renders all tabs without overflow',
      (tester) async {
    tester.view.physicalSize = const Size(640, 360);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);

    await tester.pumpWidget(const RealLifeLauncherApp(skipBootSplash: true));
    await tester.pump(const Duration(milliseconds: 200));

    await tester.tap(find.text('SETTINGS'));
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('CONNECTION & PERFORMANCE'), findsOneWidget);

    await tester.tap(find.text('LOGS'));
    await tester.pump(const Duration(milliseconds: 300));
    expect(find.text('CRASH LOGS'), findsOneWidget);
  });
}
