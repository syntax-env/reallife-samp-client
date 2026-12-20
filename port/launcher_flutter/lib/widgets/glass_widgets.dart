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
                  color: Color(0x5205060A),
                  blurRadius: 24,
                  offset: Offset(0, 10),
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
                  Color(0x12FFFFFF),
                  Color(0x00FFFFFF),
                ],
                stops: [0.0, 0.28],
              ),
            ),
            child: child,
          ),
        ),
      ),
    );
  }
}

/// Tactile press-scale wrapper with subtle physical push & iOS haptic click.
class ScaleTap extends StatefulWidget {
  final Widget child;
  final VoidCallback? onTap;
  final String? semanticLabel;

  const ScaleTap({
    super.key,
    required this.child,
    this.onTap,
    this.semanticLabel,
  });

  @override
  State<ScaleTap> createState() => _ScaleTapState();
}

class _ScaleTapState extends State<ScaleTap> {
  bool _pressed = false;

  void _handleTapDown(TapDownDetails _) {
    if (widget.onTap == null) return;
    setState(() => _pressed = true);
  }

  void _handleTapUp(TapUpDetails _) {
    if (widget.onTap == null) return;
    setState(() => _pressed = false);
    HapticFeedback.selectionClick();
    widget.onTap?.call();
  }

  void _handleTapCancel() {
    if (_pressed) setState(() => _pressed = false);
  }

  @override
  Widget build(BuildContext context) {
    final disabled = widget.onTap == null;
    final reducedMotion = MediaQuery.disableAnimationsOf(context);

    Widget content = GestureDetector(
      behavior: HitTestBehavior.opaque,
      onTapDown: disabled ? null : _handleTapDown,
      onTapUp: disabled ? null : _handleTapUp,
      onTapCancel: _handleTapCancel,
      child: AnimatedScale(
        scale: (_pressed && !reducedMotion) ? 0.975 : 1.0,
        duration: const Duration(milliseconds: 100),
        curve: Curves.easeOut,
        child: AnimatedOpacity(
          opacity: disabled ? 0.55 : (_pressed ? 0.9 : 1.0),
          duration: const Duration(milliseconds: 100),
          child: widget.child,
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
    final reducedMotion = MediaQuery.disableAnimationsOf(context);
    if (reducedMotion) {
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
      duration: const Duration(seconds: 26),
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
        final scale = 1.0 + (_bgMotion.value * 0.045);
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

/// Calibrated Vertical Navigation Rail with >= 48x48 touch targets and amber indicator.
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
          child: Column(
            children: [
              const SizedBox(height: 14),
              // Minimal Editorial RL Monogram (no neon glow)
              Container(
                width: 42,
                height: 42,
                decoration: BoxDecoration(
                  color: RLTokens.bgElevated,
                  borderRadius: BorderRadius.circular(11),
                  border: Border.all(color: RLTokens.borderActive, width: 1.2),
                ),
                alignment: Alignment.center,
                child: const Text(
                  'RL',
                  style: TextStyle(
                    color: RLTokens.accentGold,
                    fontSize: 15,
                    fontWeight: FontWeight.w900,
                    letterSpacing: -0.4,
                  ),
                ),
              ),

              const Spacer(),

              // Navigation Items (54x50 touch targets)
              ...List.generate(items.length, (i) {
                final item = items[i];
                final active = i == selectedIndex;
                return Padding(
                  padding: const EdgeInsets.symmetric(vertical: 3),
                  child: Semantics(
                    button: true,
                    selected: active,
                    label: item.label,
                    child: GestureDetector(
                      onTap: () {
                        if (!active) {
                          HapticFeedback.selectionClick();
                          onSelected(i);
                        }
                      },
                      behavior: HitTestBehavior.opaque,
                      child: SizedBox(
                        width: 78,
                        height: 52,
                        child: Stack(
                          alignment: Alignment.center,
                          children: [
                            // Left active indicator bar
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
                              height: 48,
                              decoration: BoxDecoration(
                                color: active
                                    ? const Color(0x1CFFFFFF)
                                    : Colors.transparent,
                                borderRadius: BorderRadius.circular(11),
                                border: active
                                    ? Border.all(
                                        color: RLTokens.borderSubtle,
                                        width: 1,
                                      )
                                    : null,
                              ),
                              child: Column(
                                mainAxisAlignment: MainAxisAlignment.center,
                                children: [
                                  Stack(
                                    clipBehavior: Clip.none,
                                    children: [
                                      Icon(
                                        item.icon,
                                        size: 20,
                                        color: active
                                            ? RLTokens.textPrimary
                                            : RLTokens.textMuted,
                                      ),
                                      if (item.hasAlertDot)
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
                                    item.label,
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
                                          : RLTokens.textMuted,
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
                );
              }),

              const Spacer(),

              // Bottom Discord Shortcut (44x44 minimum touch target)
              ScaleTap(
                onTap: onDiscordTap,
                semanticLabel: 'Open Discord Community',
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
              const SizedBox(height: 14),
            ],
          ),
        ),
      ),
    );
  }
}

/// Editorial segmented selector with 44px touch height and crisp active contrast.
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
            child: GestureDetector(
              onTap: () {
                if (!active) {
                  HapticFeedback.selectionClick();
                  onChanged(opt);
                }
              },
              behavior: HitTestBehavior.opaque,
              child: AnimatedContainer(
                duration: RLTokens.fast,
                curve: RLTokens.easeOut,
                decoration: BoxDecoration(
                  color: active ? RLTokens.ctaSurface : Colors.transparent,
                  borderRadius: BorderRadius.circular(6),
                ),
                alignment: Alignment.center,
                child: Text(
                  labelBuilder(opt),
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: TextStyle(
                    fontSize: 11.5,
                    fontWeight: active ? FontWeight.w800 : FontWeight.w600,
                    fontFeatures: const [FontFeature.tabularFigures()],
                    color: active ? RLTokens.textOnLight : RLTokens.textSecondary,
                  ),
                ),
              ),
            ),
          );
        }).toList(),
      ),
    );
  }
}
