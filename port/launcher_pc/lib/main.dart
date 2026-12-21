import 'package:flutter/widgets.dart';
import 'package:launcher_flutter/bridge/launcher_bridge.dart';
import 'package:launcher_flutter/main.dart' as shared_ui;

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  LauncherBridge.instance.initialize();
  runApp(const shared_ui.RealLifeLauncherApp());
}
