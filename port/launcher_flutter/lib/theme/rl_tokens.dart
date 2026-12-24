import 'package:material_ui/material_ui.dart';

/// Calibrated Obsidian & Burnished Amber design tokens for Real Life Roleplay.
/// Single primary accent (<75% saturation), off-black neutral ramp, no neon glows.
abstract final class RLTokens {
  // Off-black obsidian neutral ramp (never pure #000000)
  static const Color bgBase = Color(0xFF0A0B0F);
  static const Color bgElevated = Color(0xFF11131A);
  static const Color railBg = Color(0xDE0B0D13);
  static const Color surfaceCard = Color(0xC210131C);
  static const Color surfaceElevated = Color(0xE6161A26);
  static const Color surfaceHover = Color(0x18FFFFFF);
  static const Color surfaceInset = Color(0x94080A0F);

  // Refractive glass borders & hairlines
  static const Color borderSubtle = Color(0x1CFFFFFF);
  static const Color borderMedium = Color(0x30FFFFFF);
  static const Color borderSpecular = Color(0x42FFFFFF);
  static const Color borderActive = Color(0x94E0A43E);
  static const Color borderFocus = Color(0xCCE0A43E);

  // Single calibrated signature accent (Burnished Amber Gold, <75% saturation)
  static const Color accentGold = Color(0xFFE0A43E);
  static const Color accentGoldSoft = Color(0x26E0A43E);
  static const Color accentGoldMuted = Color(0x99E0A43E);

  // Semantic-only status tones (desaturated, WCAG AA+ contrast on obsidian)
  static const Color statusOnline = Color(0xFF34B37A);
  static const Color statusOnlineSoft = Color(0x2434B37A);
  static const Color statusDanger = Color(0xFFE05A5A);
  static const Color statusDangerSoft = Color(0x28E05A5A);
  static const Color statusInfo = Color(0xFF5BA4CF);
  static const Color statusInfoSoft = Color(0x245BA4CF);

  // Typography ink hierarchy
  static const Color textPrimary = Color(0xFFF5F6F8);
  static const Color textSecondary = Color(0xCCE4E7EE);
  static const Color textMuted = Color(0x999AA3B5);
  static const Color textOnLight = Color(0xFF0A0B0F);
  static const Color ctaSurface = Color(0xFFF4F5F7);
  static const Color ctaHover = Color(0xFFFFFFFF);

  // Geometry & responsive breakpoints
  static const double radiusSm = 8;
  static const double radiusMd = 12;
  static const double radiusLg = 16;
  static const double radiusPill = 999;
  static const double minTouchTarget = 44;
  static const double compactBreakpoint = 680;
  static const double wideBreakpoint = 920;

  // Motion
  static const Duration fast = Duration(milliseconds: 140);
  static const Duration smooth = Duration(milliseconds: 220);
  static const Duration standard = Duration(milliseconds: 280);
  static const Curve easeOut = Curves.easeOutCubic;
}
