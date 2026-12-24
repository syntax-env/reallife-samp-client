import 'package:material_ui/material_ui.dart';

/// Midnight Slate & Sapphire Crown design tokens for Real Life Roleplay.
/// Tailored to the faceted sapphire R & gold crown emblem:
/// - Off-black midnight slate neutral ramp (never pure #000000)
/// - Single primary signature accent: Cobalt Sapphire (#2589F5)
/// - Zero neon glows, zero purple/lila gradients, WCAG AA+ ink contrast
abstract final class RLTokens {
  // Midnight slate neutral ramp
  static const Color bgBase = Color(0xFF0B0E14);
  static const Color bgElevated = Color(0xFF121722);
  static const Color navBg = Color(0xCC0D111A);
  static const Color surfaceCard = Color(0xCC121723);
  static const Color surfaceElevated = Color(0xE8171D2B);
  static const Color surfaceHover = Color(0x16FFFFFF);
  static const Color surfaceInset = Color(0xAD0A0D14);

  // Crisp hairline borders & specular edges
  static const Color borderSubtle = Color(0x18FFFFFF);
  static const Color borderMedium = Color(0x2BFFFFFF);
  static const Color borderActive = Color(0x992589F5);
  static const Color borderFocus = Color(0xCC3B9BFF);

  // Primary signature accent: Cobalt Sapphire (matches the R emblem)
  static const Color accent = Color(0xFF2589F5);
  static const Color accentHover = Color(0xFF3B9BFF);
  static const Color accentSoft = Color(0x262589F5);

  // Subtle crown gold (used strictly for update/warning micro-accents)
  static const Color crownGold = Color(0xFFE5A93B);
  static const Color crownGoldSoft = Color(0x24E5A93B);

  // Semantic-only status tones
  static const Color statusOnline = Color(0xFF2ECC85);
  static const Color statusOnlineSoft = Color(0x222ECC85);
  static const Color statusDanger = Color(0xFFE55353);
  static const Color statusDangerSoft = Color(0x26E55353);

  // High-contrast ink hierarchy
  static const Color textPrimary = Color(0xFFF8FAFC);
  static const Color textSecondary = Color(0xC9CBD5E1);
  static const Color textMuted = Color(0x998492A6);
  static const Color textOnAccent = Color(0xFFFFFFFF);
  static const Color textOnLight = Color(0xFF0B0E14);

  // Geometry & responsive breakpoints
  static const double radiusSm = 8;
  static const double radiusMd = 12;
  static const double radiusLg = 16;
  static const double radiusPill = 999;
  static const double minTouchTarget = 44;
  static const double compactBreakpoint = 680;
  static const double maxContentWidth = 960;

  // Motion
  static const Duration fast = Duration(milliseconds: 140);
  static const Duration smooth = Duration(milliseconds: 220);
  static const Duration standard = Duration(milliseconds: 280);
  static const Curve easeOut = Curves.easeOutCubic;
}
