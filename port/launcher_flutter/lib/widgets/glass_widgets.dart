import 'dart:ui';
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import '../theme/rl_tokens.dart';

/// Refractive smoked-glass container with 1px physical edge specular highlight.
/// Zero neon outer glow; tinted depth shadow only when elevated.
class EditorialPanel extends StatelessWidget {
  final Widget child;
  final EdgeInsetsGeometry padding;
  final double borderRadius;
  final Color? color;
  final Color? borderColor;
  final bool elevated;

  const EditorialPanel({
    super.key,
    required this.child,
    this.padding = const EdgeInsets.all(16),
    this.borderRadius = RLTokens.radiusLg,
    this.color,
    this.borderColor,
    this.elevated = false,
  });

  @override
  Widget build(BuildContext context) {
    final radius = BorderRadius.circular(borderRadius);
    return Container(
      decoration: BoxDecoration(
        borderRadius: radius,
        boxShadow: elevated
            ? const [
                BoxShadow(
                  color: Color(0x5A05060A),
                  blurRadius: 28,
                  offset: Offset(0, 12),
                ),
              ]
            : null,
      ),
      child: ClipRRect(
        borderRadius: radius,
        child: BackdropFilter(
          filter: ImageFilter.blur(sigmaX: 18, sigmaY: 18),
          child: Container(
            padding: padding,
            decoration: BoxDecoration(
              color: color ?? RLTokens.surfaceCard,
              borderRadius: radius,
              border: Border.all(
                color: borderColor ?? RLTokens.borderSubtle,
                width: 1.0,
              ),
              gradient: const LinearGradient(
                begin: Alignment.topCenter,
                end: Alignment.bottomCenter,
                colors: [
                  Color(0x16FFFFFF),
                  Color(0x00FFFFFF),
                ],
                stops: [0.0, 0.30],
              ),
            ),
            child: child,
          ),
        ),
      ),
    );
  }
}

/// Tactile press-scale wrapper with pointer cursor, hover highlight,
/// keyboard focus ring, and subtle physical push.
class ScaleTap extends StatefulWidget {
  final Widget child;
  final VoidCallback? onTap;
  final String? semanticLabel;
  final double focusBorderRadius;

  const ScaleTap({
    super.key,
    required this.child,
    this.onTap,
    this.semanticLabel,
    this.focusBorderRadius = RLTokens.radiusSm,
  });

  @override
  State<ScaleTap> createState() => _ScaleTapState();
}

class _ScaleTapState extends State<ScaleTap> {
  bool _pressed = false;
  bool _hovered = false;
  bool _focused = false;

  void _trigger() {
    if (widget.onTap == null) return;
    HapticFeedback.selectionClick();
    widget.onTap?.call();
  }

  @override
  Widget build(BuildContext context) {
    final disabled = widget.onTap == null;
    final reducedMotion = MediaQuery.disableAnimationsOf(context);

    Widget content = FocusableActionDetector(
      enabled: !disabled,
      mouseCursor: disabled
          ? SystemMouseCursors.basic
          : SystemMouseCursors.click,
      onShowHoverHighlight: (h) {
        if (_hovered != h) setState(() => _hovered = h);
      },
      onShowFocusHighlight: (f) {
        if (_focused != f) setState(() => _focused = f);
      },
      actions: <Type, Action<Intent>>{
        ActivateIntent: CallbackAction<ActivateIntent>(
          onInvoke: (_) {
            _trigger();
            return null;
          },
        ),
      },
      child: GestureDetector(
        behavior: HitTestBehavior.opaque,
        onTapDown: disabled ? null : (_) => setState(() => _pressed = true),
        onTapUp: disabled
            ? null
            : (_) {
                setState(() => _pressed = false);
                _trigger();
              },
        onTapCancel: () {
          if (_pressed) setState(() => _pressed = false);
        },
        child: AnimatedScale(
          scale: (_pressed && !reducedMotion) ? 0.978 : 1.0,
          duration: const Duration(milliseconds: 100),
          curve: Curves.easeOut,
          child: AnimatedContainer(
            duration: RLTokens.fast,
            foregroundDecoration: BoxDecoration(
              borderRadius: BorderRadius.circular(widget.focusBorderRadius),
              color: (!disabled && _hovered && !_pressed)
                  ? const Color(0x0FFFFFFF)
                  : Colors.transparent,
              border: _focused
                  ? Border.all(color: RLTokens.borderFocus, width: 1.5)
                  : null,
            ),
            child: AnimatedOpacity(
              opacity: disabled ? 0.52 : (_pressed ? 0.90 : 1.0),
              duration: const Duration(milliseconds: 100),
              child: widget.child,
            ),
          ),
        ),
      ),
    );

    if (widget.semanticLabel != null) {
      content = Semantics(
        button: true,
        enabled: !disabled,
        label: widget.semanticLabel,
        child: content,
      );
    }

    return content;
  }
}

/// Isolated perpetual breathing indicator dot.
/// Lives in its own StatefulWidget so ticks never rebuild parent layouts.
class LiveStatusDot extends StatefulWidget {
  final Color color;
  final double size;

  const LiveStatusDot({
    super.key,
    required this.color,
    this.size = 7,
  });

  @override
  State<LiveStatusDot> createState() => _LiveStatusDotState();
}

class _LiveStatusDotState extends State<LiveStatusDot>
    with SingleTickerProviderStateMixin {
  late final AnimationController _ctrl;

  @override
  void initState() {
    super.initState();
    _ctrl = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 1900),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _ctrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    if (MediaQuery.disableAnimationsOf(context)) {
      return Container(
        width: widget.size,
        height: widget.size,
        decoration: BoxDecoration(color: widget.color, shape: BoxShape.circle),
      );
    }

    return SizedBox(
      width: widget.size * 2.1,
      height: widget.size * 2.1,
      child: Stack(
        alignment: Alignment.center,
        children: [
          AnimatedBuilder(
            animation: _ctrl,
            builder: (context, _) {
              final t = Curves.easeInOut.transform(_ctrl.value);
              return Transform.scale(
                scale: 1.0 + (t * 0.95),
                child: Opacity(
                  opacity: (1.0 - t) * 0.38,
                  child: Container(
                    width: widget.size,
                    height: widget.size,
                    decoration: BoxDecoration(
                      color: widget.color,
                      shape: BoxShape.circle,
                    ),
                  ),
                ),
              );
            },
          ),
          Container(
            width: widget.size,
            height: widget.size,
            decoration: BoxDecoration(
              color: widget.color,
              shape: BoxShape.circle,
            ),
          ),
        ],
      ),
    );
  }
}

/// Isolated animated skeleton shimmer block for loading states (no generic spinners).
class SkeletonShimmer extends StatefulWidget {
  final double height;
  final double? width;
  final double borderRadius;

  const SkeletonShimmer({
    super.key,
    required this.height,
    this.width,
    this.borderRadius = 6,
  });

  @override
  State<SkeletonShimmer> createState() => _SkeletonShimmerState();
}

class _SkeletonShimmerState extends State<SkeletonShimmer>
    with SingleTickerProviderStateMixin {
  late final AnimationController _ctrl;

  @override
  void initState() {
    super.initState();
    _ctrl = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 1400),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _ctrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    if (MediaQuery.disableAnimationsOf(context)) {
      return Container(
        width: widget.width,
        height: widget.height,
        decoration: BoxDecoration(
          color: const Color(0x14FFFFFF),
          borderRadius: BorderRadius.circular(widget.borderRadius),
        ),
      );
    }

    return AnimatedBuilder(
      animation: _ctrl,
      builder: (context, _) {
        final alpha = 0.06 + (Curves.easeInOut.transform(_ctrl.value) * 0.08);
        return Container(
          width: widget.width,
          height: widget.height,
          decoration: BoxDecoration(
            color: Colors.white.withValues(alpha: alpha),
            borderRadius: BorderRadius.circular(widget.borderRadius),
          ),
        );
      },
    );
  }
}

/// Isolated slow Ken Burns backdrop so its animation never rebuilds the shell.
class AmbientBackdrop extends StatefulWidget {
  final String assetPath;

  const AmbientBackdrop({super.key, required this.assetPath});

  @override
  State<AmbientBackdrop> createState() => _AmbientBackdropState();
}

class _AmbientBackdropState extends State<AmbientBackdrop>
    with SingleTickerProviderStateMixin {
  late final AnimationController _bgMotion;

  @override
  void initState() {
    super.initState();
    _bgMotion = AnimationController(
      vsync: this,
      duration: const Duration(seconds: 28),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _bgMotion.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final img = Image.asset(
      widget.assetPath,
      fit: BoxFit.cover,
      errorBuilder: (_, _, _) => Container(color: RLTokens.bgBase),
    );

    if (MediaQuery.disableAnimationsOf(context)) {
      return img;
    }

    return AnimatedBuilder(
      animation: _bgMotion,
      builder: (context, child) {
        final scale = 1.0 + (_bgMotion.value * 0.04);
        return Transform.scale(scale: scale, child: child);
      },
      child: img,
    );
  }
}

class RailNavItem {
  final String label;
  final IconData icon;
  final bool hasAlertDot;

  const RailNavItem({
    required this.label,
    required this.icon,
    this.hasAlertDot = false,
  });
}

/// Calibrated Vertical Navigation Rail with >= 48x48 touch targets, hover/focus
/// states, amber active indicator, and compact-height safety.
class ConsoleSidebarRail extends StatelessWidget {
  final int selectedIndex;
  final ValueChanged<int> onSelected;
  final List<RailNavItem> items;
  final VoidCallback onDiscordTap;

  const ConsoleSidebarRail({
    super.key,
    required this.selectedIndex,
    required this.onSelected,
    required this.items,
    required this.onDiscordTap,
  });

  @override
  Widget build(BuildContext context) {
    return ClipRect(
      child: BackdropFilter(
        filter: ImageFilter.blur(sigmaX: 22, sigmaY: 22),
        child: Container(
          width: 78,
          decoration: const BoxDecoration(
            color: RLTokens.railBg,
            border: Border(
              right: BorderSide(color: RLTokens.borderSubtle, width: 1),
            ),
          ),
          child: LayoutBuilder(
            builder: (context, constraints) {
              final compactHeight = constraints.maxHeight < 380;
              return Column(
                children: [
                  SizedBox(height: compactHeight ? 8 : 14),
                  // Real Life Roleplay Brand Emblem
                  Container(
                    width: 44,
                    height: 44,
                    padding: const EdgeInsets.all(5),
                    decoration: BoxDecoration(
                      color: RLTokens.bgElevated,
                      borderRadius: BorderRadius.circular(11),
                      border: Border.all(
                        color: RLTokens.borderMedium,
                        width: 1.0,
                      ),
                    ),
                    alignment: Alignment.center,
                    child: Image.asset(
                      'assets/images/rl_logo.png',
                      fit: BoxFit.contain,
                      errorBuilder: (_, _, _) => const Text(
                        'RL',
                        style: TextStyle(
                          color: RLTokens.accentGold,
                          fontSize: 15,
                          fontWeight: FontWeight.w900,
                          letterSpacing: -0.4,
                        ),
                      ),
                    ),
                  ),
                  Expanded(
                    child: Center(
                      child: SingleChildScrollView(
                        padding: const EdgeInsets.symmetric(vertical: 6),
                        child: Column(
                          mainAxisSize: MainAxisSize.min,
                          children: List.generate(items.length, (i) {
                            return _RailButton(
                              item: items[i],
                              active: i == selectedIndex,
                              compact: compactHeight,
                              onTap: () => onSelected(i),
                            );
                          }),
                        ),
                      ),
                    ),
                  ),
                  // Bottom Discord Shortcut (44x44 minimum touch target)
                  Tooltip(
                    message: 'Discord Community',
                    child: ScaleTap(
                      onTap: onDiscordTap,
                      semanticLabel: 'Open Discord Community',
                      focusBorderRadius: 11,
                      child: Container(
                        width: RLTokens.minTouchTarget,
                        height: RLTokens.minTouchTarget,
                        decoration: BoxDecoration(
                          color: const Color(0x14FFFFFF),
                          borderRadius: BorderRadius.circular(11),
                          border: Border.all(color: RLTokens.borderSubtle),
                        ),
                        alignment: Alignment.center,
                        child: const Icon(
                          Icons.forum_rounded,
                          color: RLTokens.textSecondary,
                          size: 19,
                        ),
                      ),
                    ),
                  ),
                  SizedBox(height: compactHeight ? 8 : 14),
                ],
              );
            },
          ),
        ),
      ),
    );
  }
}

class _RailButton extends StatefulWidget {
  final RailNavItem item;
  final bool active;
  final bool compact;
  final VoidCallback onTap;

  const _RailButton({
    required this.item,
    required this.active,
    required this.compact,
    required this.onTap,
  });

  @override
  State<_RailButton> createState() => _RailButtonState();
}

class _RailButtonState extends State<_RailButton> {
  bool _hovered = false;
  bool _focused = false;

  void _activate() {
    if (!widget.active) {
      HapticFeedback.selectionClick();
      widget.onTap();
    }
  }

  @override
  Widget build(BuildContext context) {
    final active = widget.active;
    final tileHeight = widget.compact ? 46.0 : 52.0;

    return Padding(
      padding: EdgeInsets.symmetric(vertical: widget.compact ? 2 : 3),
      child: Semantics(
        button: true,
        selected: active,
        label: widget.item.label,
        child: FocusableActionDetector(
          mouseCursor: SystemMouseCursors.click,
          onShowHoverHighlight: (h) {
            if (_hovered != h) setState(() => _hovered = h);
          },
          onShowFocusHighlight: (f) {
            if (_focused != f) setState(() => _focused = f);
          },
          actions: <Type, Action<Intent>>{
            ActivateIntent: CallbackAction<ActivateIntent>(
              onInvoke: (_) {
                _activate();
                return null;
              },
            ),
          },
          child: GestureDetector(
            onTap: _activate,
            behavior: HitTestBehavior.opaque,
            child: SizedBox(
              width: 78,
              height: tileHeight,
              child: Stack(
                alignment: Alignment.center,
                children: [
                  Positioned(
                    left: 0,
                    child: AnimatedContainer(
                      duration: RLTokens.smooth,
                      curve: RLTokens.easeOut,
                      width: active ? 3 : 0,
                      height: active ? 26 : 0,
                      decoration: const BoxDecoration(
                        color: RLTokens.accentGold,
                        borderRadius: BorderRadius.horizontal(
                          right: Radius.circular(3),
                        ),
                      ),
                    ),
                  ),
                  AnimatedContainer(
                    duration: RLTokens.fast,
                    width: 56,
                    height: tileHeight - 4,
                    decoration: BoxDecoration(
                      color: active
                          ? const Color(0x1EFFFFFF)
                          : (_hovered
                              ? RLTokens.surfaceHover
                              : Colors.transparent),
                      borderRadius: BorderRadius.circular(11),
                      border: _focused
                          ? Border.all(color: RLTokens.borderFocus, width: 1.4)
                          : (active
                              ? Border.all(
                                  color: RLTokens.borderMedium,
                                  width: 1,
                                )
                              : null),
                    ),
                    child: Column(
                      mainAxisAlignment: MainAxisAlignment.center,
                      children: [
                        Stack(
                          clipBehavior: Clip.none,
                          children: [
                            Icon(
                              widget.item.icon,
                              size: 20,
                              color: active
                                  ? RLTokens.accentGold
                                  : (_hovered
                                      ? RLTokens.textPrimary
                                      : RLTokens.textMuted),
                            ),
                            if (widget.item.hasAlertDot)
                              Positioned(
                                top: -2,
                                right: -4,
                                child: Container(
                                  width: 7,
                                  height: 7,
                                  decoration: const BoxDecoration(
                                    color: RLTokens.statusDanger,
                                    shape: BoxShape.circle,
                                  ),
                                ),
                              ),
                          ],
                        ),
                        const SizedBox(height: 3),
                        Text(
                          widget.item.label,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                          style: TextStyle(
                            fontSize: 9.5,
                            fontWeight: active
                                ? FontWeight.w800
                                : FontWeight.w600,
                            letterSpacing: 0.6,
                            color: active
                                ? RLTokens.textPrimary
                                : (_hovered
                                    ? RLTokens.textSecondary
                                    : RLTokens.textMuted),
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Editorial segmented selector with 44px touch height, pointer cursor, and hover feedback.
class EditorialSegmented<T> extends StatelessWidget {
  final List<T> options;
  final T selected;
  final String Function(T) labelBuilder;
  final ValueChanged<T> onChanged;

  const EditorialSegmented({
    super.key,
    required this.options,
    required this.selected,
    required this.labelBuilder,
    required this.onChanged,
  });

  @override
  Widget build(BuildContext context) {
    return Container(
      height: RLTokens.minTouchTarget,
      padding: const EdgeInsets.all(3),
      decoration: BoxDecoration(
        color: RLTokens.surfaceInset,
        borderRadius: BorderRadius.circular(RLTokens.radiusSm),
        border: Border.all(color: RLTokens.borderSubtle),
      ),
      child: Row(
        children: options.map((opt) {
          final active = opt == selected;
          return Expanded(
            child: _SegmentOption(
              label: labelBuilder(opt),
              active: active,
              onTap: () {
                if (!active) {
                  HapticFeedback.selectionClick();
                  onChanged(opt);
                }
              },
            ),
          );
        }).toList(),
      ),
    );
  }
}

class _SegmentOption extends StatefulWidget {
  final String label;
  final bool active;
  final VoidCallback onTap;

  const _SegmentOption({
    required this.label,
    required this.active,
    required this.onTap,
  });

  @override
  State<_SegmentOption> createState() => _SegmentOptionState();
}

class _SegmentOptionState extends State<_SegmentOption> {
  bool _hovered = false;

  @override
  Widget build(BuildContext context) {
    return MouseRegion(
      cursor: SystemMouseCursors.click,
      onEnter: (_) => setState(() => _hovered = true),
      onExit: (_) => setState(() => _hovered = false),
      child: GestureDetector(
        onTap: widget.onTap,
        behavior: HitTestBehavior.opaque,
        child: AnimatedContainer(
          duration: RLTokens.fast,
          curve: RLTokens.easeOut,
          decoration: BoxDecoration(
            color: widget.active
                ? RLTokens.ctaSurface
                : (_hovered ? RLTokens.surfaceHover : Colors.transparent),
            borderRadius: BorderRadius.circular(6),
          ),
          alignment: Alignment.center,
          child: Text(
            widget.label,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: TextStyle(
              fontSize: 11.5,
              fontWeight: widget.active ? FontWeight.w800 : FontWeight.w600,
              fontFeatures: const [FontFeature.tabularFigures()],
              color: widget.active
                  ? RLTokens.textOnLight
                  : (_hovered ? RLTokens.textPrimary : RLTokens.textSecondary),
            ),
          ),
        ),
      ),
    );
  }
}

/// Full-bleed refractive loading screen used on launcher boot and game launch.
class LauncherLoadingOverlay extends StatefulWidget {
  final String eyebrow;
  final String title;
  final String subtitle;
  final double? progress;
  final VoidCallback? onCancel;

  const LauncherLoadingOverlay({
    super.key,
    required this.eyebrow,
    required this.title,
    required this.subtitle,
    this.progress,
    this.onCancel,
  });

  @override
  State<LauncherLoadingOverlay> createState() => _LauncherLoadingOverlayState();
}

class _LauncherLoadingOverlayState extends State<LauncherLoadingOverlay>
    with SingleTickerProviderStateMixin {
  late final AnimationController _pulse;

  @override
  void initState() {
    super.initState();
    _pulse = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 2200),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _pulse.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final reducedMotion = MediaQuery.disableAnimationsOf(context);

    final logo = SizedBox(
      width: 88,
      height: 88,
      child: Image.asset(
        'assets/images/rl_logo.png',
        fit: BoxFit.contain,
        errorBuilder: (_, _, _) => Container(
          decoration: BoxDecoration(
            color: RLTokens.bgElevated,
            borderRadius: BorderRadius.circular(18),
            border: Border.all(color: RLTokens.borderActive),
          ),
          alignment: Alignment.center,
          child: const Text(
            'RL',
            style: TextStyle(
              color: RLTokens.accentGold,
              fontSize: 28,
              fontWeight: FontWeight.w900,
            ),
          ),
        ),
      ),
    );

    return ColoredBox(
      color: const Color(0xEB0A0B0F),
      child: BackdropFilter(
        filter: ImageFilter.blur(sigmaX: 20, sigmaY: 20),
        child: SafeArea(
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 420),
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 28),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (reducedMotion)
                      logo
                    else
                      AnimatedBuilder(
                        animation: _pulse,
                        builder: (context, child) {
                          final scale = 0.98 +
                              (Curves.easeInOut.transform(_pulse.value) * 0.04);
                          return Transform.scale(scale: scale, child: child);
                        },
                        child: logo,
                      ),
                    const SizedBox(height: 18),
                    Text(
                      widget.eyebrow,
                      textAlign: TextAlign.center,
                      style: const TextStyle(
                        color: RLTokens.accentGold,
                        fontSize: 10.5,
                        fontWeight: FontWeight.w800,
                        letterSpacing: 2.2,
                      ),
                    ),
                    const SizedBox(height: 6),
                    Text(
                      widget.title,
                      textAlign: TextAlign.center,
                      style: const TextStyle(
                        color: RLTokens.textPrimary,
                        fontSize: 22,
                        fontWeight: FontWeight.w900,
                        letterSpacing: -0.4,
                      ),
                    ),
                    const SizedBox(height: 8),
                    Text(
                      widget.subtitle,
                      textAlign: TextAlign.center,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: RLTokens.textSecondary,
                        fontSize: 12.5,
                        fontWeight: FontWeight.w500,
                        height: 1.4,
                      ),
                    ),
                    const SizedBox(height: 22),
                    ClipRRect(
                      borderRadius: BorderRadius.circular(3),
                      child: LinearProgressIndicator(
                        value: widget.progress?.clamp(0.0, 1.0),
                        minHeight: 3,
                        backgroundColor: const Color(0x24FFFFFF),
                        valueColor: const AlwaysStoppedAnimation<Color>(
                          RLTokens.accentGold,
                        ),
                      ),
                    ),
                    if (widget.onCancel != null) ...[
                      const SizedBox(height: 18),
                      ScaleTap(
                        onTap: widget.onCancel,
                        semanticLabel: 'Hide loading screen',
                        child: Container(
                          height: 36,
                          padding: const EdgeInsets.symmetric(horizontal: 16),
                          decoration: BoxDecoration(
                            color: const Color(0x14FFFFFF),
                            borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                            border: Border.all(color: RLTokens.borderSubtle),
                          ),
                          alignment: Alignment.center,
                          child: const Text(
                            'HIDE',
                            style: TextStyle(
                              color: RLTokens.textSecondary,
                              fontSize: 11,
                              fontWeight: FontWeight.w800,
                              letterSpacing: 1.0,
                            ),
                          ),
                        ),
                      ),
                    ],
                  ],
                ),
              ),
            ),
          ),
        ),
      ),
    );
  }
}
