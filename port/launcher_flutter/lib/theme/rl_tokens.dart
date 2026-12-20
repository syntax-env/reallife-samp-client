import 'package:material_ui/material_ui.dart';

/// Calibrated Obsidian & Burnished Amber design tokens for Real Life Roleplay.
/// Single primary accent (<80% saturation), off-black neutral ramp, no neon glows.
abstract final class RLTokens {
  // Off-black obsidian neutral ramp (never pure #000000)
  static const Color bgBase = Color(0xFF0A0B0F);
  static const Color bgElevated = Color(0xFF11131A);
  static const Color railBg = Color(0xD90B0D13);
  static const Color surfaceCard = Color(0xBD10131C);
  static const Color surfaceElevated = Color(0xE0161A26);
  static const Color surfaceInset = Color(0x8A080A0F);

  // Refractive glass borders & hairlines
  static const Color borderSubtle = Color(0x1AFFFFFF);
  static const Color borderMedium = Color(0x2EFFFFFF);
  static const Color borderSpecular = Color(0x3DFFFFFF);
  static const Color borderActive = Color(0x88E0A43E);

  // Single calibrated signature accent (Burnished Amber Gold, <75% saturation)
  static const Color accentGold = Color(0xFFE0A43E);
  static const Color accentGoldSoft = Color(0x26E0A43E);
  static const Color accentGoldMuted = Color(0x99E0A43E);

  // Semantic-only status tones (desaturated, high contrast)
  static const Color statusOnline = Color(0xFF34B37A);
  static const Color statusOnlineSoft = Color(0x2434B37A);
  static const Color statusDanger = Color(0xFFD95353);
  static const Color statusDangerSoft = Color(0x26D95353);
  static const Color statusInfo = Color(0xFF5BA4CF);
  static const Color statusInfoSoft = Color(0x245BA4CF);

  // Typography ink hierarchy (WCAG AA+ contrast on dark obsidian)
  static const Color textPrimary = Color(0xFFF5F6F8);
  static const Color textSecondary = Color(0xC7E4E7EE);
  static const Color textMuted = Color(0x8A9AA3B5);
  static const Color textOnLight = Color(0xFF0A0B0F);
  static const Color ctaSurface = Color(0xFFF4F5F7);

  // Geometry
  static const double radiusSm = 8;
  static const double radiusMd = 12;
  static const double radiusLg = 16;
  static const double radiusPill = 999;

  // Touch target minimum (Apple HIG / UI-UX Pro Max)
  static const double minTouchTarget = 44;

  // Motion
  static const Duration fast = Duration(milliseconds: 140);
  static const Duration smooth = Duration(milliseconds: 220);
  static const Duration standard = Duration(milliseconds: 280);
  static const Curve easeOut = Curves.easeOutCubic;
}
