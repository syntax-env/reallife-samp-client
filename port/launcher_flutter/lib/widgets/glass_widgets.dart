import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import '../theme/rl_tokens.dart';

/// High-performance frosted-look midnight-slate surface.
/// Uses crisp alpha-blended slate + top specular hairline instead of per-frame
/// BackdropFilter GPU blur passes so all animations stay locked at 60–120 FPS.
class GlassSurface extends StatelessWidget {
  final Widget child;
  final EdgeInsetsGeometry padding;
  final double borderRadius;
  final Color? color;
  final Color? borderColor;
  final bool elevated;

  const GlassSurface({
    super.key,
    required this.child,
    this.padding = const EdgeInsets.all(16),
    this.borderRadius = RLTokens.radiusMd,
    this.color,
    this.borderColor,
    this.elevated = false,
  });

  @override
  Widget build(BuildContext context) {
    final radius = BorderRadius.circular(borderRadius);
    return Container(
      padding: padding,
      decoration: BoxDecoration(
        color: color ?? const Color(0xE8121723),
        borderRadius: radius,
        border: Border.all(
          color: borderColor ?? RLTokens.borderSubtle,
          width: 1.0,
        ),
        gradient: const LinearGradient(
          begin: Alignment.topCenter,
          end: Alignment.bottomCenter,
          colors: [
            Color(0x14FFFFFF),
            Color(0x00FFFFFF),
          ],
          stops: [0.0, 0.24],
        ),
        boxShadow: elevated
            ? const [
                BoxShadow(
                  color: Color(0x4D04060A),
                  blurRadius: 20,
                  offset: Offset(0, 8),
                ),
              ]
            : null,
      ),
      child: child,
    );
  }
}

/// Lightweight tactile interactive wrapper with pointer cursor, crisp hover
/// highlight, keyboard focus ring, and fast press scale (single implicit tween).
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

    Widget inner = DecoratedBox(
      position: DecorationPosition.foreground,
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(widget.focusBorderRadius),
        color: (!disabled && _hovered && !_pressed)
            ? const Color(0x12FFFFFF)
            : Colors.transparent,
        border: _focused
            ? Border.all(color: RLTokens.borderFocus, width: 1.5)
            : null,
      ),
      child: disabled ? Opacity(opacity: 0.48, child: widget.child) : widget.child,
    );

    if (!reducedMotion) {
      inner = AnimatedScale(
        scale: _pressed ? 0.975 : 1.0,
        duration: const Duration(milliseconds: 80),
        curve: Curves.easeOutCubic,
        child: inner,
      );
    }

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
        child: inner,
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

/// Isolated RepaintBoundary status dot with gentle opacity breathing.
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
      duration: const Duration(milliseconds: 2200),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _ctrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final dot = Container(
      width: widget.size,
      height: widget.size,
      decoration: BoxDecoration(color: widget.color, shape: BoxShape.circle),
    );

    if (MediaQuery.disableAnimationsOf(context)) {
      return dot;
    }

    return RepaintBoundary(
      child: FadeTransition(
        opacity: Tween<double>(begin: 0.45, end: 1.0).animate(
          CurvedAnimation(parent: _ctrl, curve: Curves.easeInOut),
        ),
        child: dot,
      ),
    );
  }
}

/// Isolated RepaintBoundary skeleton shimmer block for loading states.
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
      duration: const Duration(milliseconds: 1200),
    )..repeat(reverse: true);
  }

  @override
  void dispose() {
    _ctrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final box = Container(
      width: widget.width,
      height: widget.height,
      decoration: BoxDecoration(
        color: const Color(0x1CFFFFFF),
        borderRadius: BorderRadius.circular(widget.borderRadius),
      ),
    );

    if (MediaQuery.disableAnimationsOf(context)) {
      return box;
    }

    return RepaintBoundary(
      child: FadeTransition(
        opacity: Tween<double>(begin: 0.35, end: 0.95).animate(
          CurvedAnimation(parent: _ctrl, curve: Curves.easeInOut),
        ),
        child: box,
      ),
    );
  }
}

/// Cached full-bleed static backdrop wrapped in RepaintBoundary.
/// Eliminates continuous 60fps full-screen image re-rasterization lag.
class AmbientBackdrop extends StatelessWidget {
  final String assetPath;

  const AmbientBackdrop({super.key, required this.assetPath});

  @override
  Widget build(BuildContext context) {
    return RepaintBoundary(
      child: Image.asset(
        assetPath,
        fit: BoxFit.cover,
        filterQuality: FilterQuality.medium,
        gaplessPlayback: true,
        errorBuilder: (_, _, _) => const ColoredBox(color: RLTokens.bgBase),
      ),
    );
  }
}

class TopNavItem {
  final String label;
  final IconData icon;
  final bool hasAlertDot;

  const TopNavItem({
    required this.label,
    required this.icon,
    this.hasAlertDot = false,
  });
}

/// Sleek floating top command bar (wrapped in RepaintBoundary for zero overdraw).
class TopCommandBar extends StatelessWidget {
  final int selectedIndex;
  final ValueChanged<int> onSelected;
  final List<TopNavItem> items;
  final bool serverOnline;
  final String statusLabel;
  final String versionLabel;
  final VoidCallback onRefreshStatus;
  final VoidCallback onCheckUpdate;
  final VoidCallback onDiscordTap;

  const TopCommandBar({
    super.key,
    required this.selectedIndex,
    required this.onSelected,
    required this.items,
    required this.serverOnline,
    required this.statusLabel,
    required this.versionLabel,
    required this.onRefreshStatus,
    required this.onCheckUpdate,
    required this.onDiscordTap,
  });

  @override
  Widget build(BuildContext context) {
    return RepaintBoundary(
      child: LayoutBuilder(
        builder: (context, constraints) {
          final compact = constraints.maxWidth < RLTokens.compactBreakpoint;
          final hPad = compact ? 14.0 : 24.0;

          return Padding(
            padding: EdgeInsets.fromLTRB(hPad, compact ? 10 : 16, hPad, 0),
            child: GlassSurface(
              padding: EdgeInsets.symmetric(
                horizontal: compact ? 10 : 14,
                vertical: 6,
              ),
              borderRadius: RLTokens.radiusMd,
              color: const Color(0xEB0D111A),
              borderColor: RLTokens.borderSubtle,
              child: Row(
                children: [
                  Row(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      SizedBox(
                        width: 30,
                        height: 30,
                        child: Image.asset(
                          'assets/images/rl_logo.png',
                          fit: BoxFit.contain,
                          gaplessPlayback: true,
                          errorBuilder: (_, _, _) => Container(
                            decoration: BoxDecoration(
                              color: RLTokens.accentSoft,
                              borderRadius: BorderRadius.circular(7),
                            ),
                            alignment: Alignment.center,
                            child: const Text(
                              'RL',
                              style: TextStyle(
                                color: RLTokens.accent,
                                fontSize: 12,
                                fontWeight: FontWeight.w900,
                              ),
                            ),
                          ),
                        ),
                      ),
                      if (!compact) ...[
                        const SizedBox(width: 9),
                        const Text(
                          'REAL LIFE',
                          style: TextStyle(
                            color: RLTokens.textPrimary,
                            fontSize: 13,
                            fontWeight: FontWeight.w900,
                            letterSpacing: 1.2,
                          ),
                        ),
                      ],
                    ],
                  ),

                  Container(
                    width: 1,
                    height: 20,
                    margin: EdgeInsets.symmetric(horizontal: compact ? 10 : 16),
                    color: RLTokens.borderSubtle,
                  ),

                  Row(
                    mainAxisSize: MainAxisSize.min,
                    children: List.generate(items.length, (i) {
                      return Padding(
                        padding: const EdgeInsets.only(right: 4),
                        child: _TopTabPill(
                          item: items[i],
                          active: i == selectedIndex,
                          compact: compact,
                          onTap: () => onSelected(i),
                        ),
                      );
                    }),
                  ),

                  const Spacer(),

                  Flexible(
                    child: ScaleTap(
                      onTap: onRefreshStatus,
                      semanticLabel: 'Refresh server status',
                      focusBorderRadius: RLTokens.radiusPill,
                      child: Container(
                        height: 34,
                        padding: const EdgeInsets.symmetric(horizontal: 11),
                        decoration: BoxDecoration(
                          color: RLTokens.surfaceInset,
                          borderRadius: BorderRadius.circular(
                            RLTokens.radiusPill,
                          ),
                          border: Border.all(color: RLTokens.borderSubtle),
                        ),
                        child: Row(
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            LiveStatusDot(
                              color: serverOnline
                                  ? RLTokens.statusOnline
                                  : RLTokens.crownGold,
                              size: 6,
                            ),
                            const SizedBox(width: 7),
                            Flexible(
                              child: Text(
                                statusLabel,
                                maxLines: 1,
                                overflow: TextOverflow.ellipsis,
                                style: const TextStyle(
                                  color: RLTokens.textPrimary,
                                  fontSize: 11,
                                  fontWeight: FontWeight.w700,
                                  letterSpacing: 0.5,
                                  fontFeatures: [FontFeature.tabularFigures()],
                                ),
                              ),
                            ),
                          ],
                        ),
                      ),
                    ),
                  ),

                  if (!compact) ...[
                    const SizedBox(width: 8),
                    Tooltip(
                      message: 'Check for updates',
                      child: ScaleTap(
                        onTap: onCheckUpdate,
                        semanticLabel: 'Check for launcher updates',
                        focusBorderRadius: RLTokens.radiusSm,
                        child: Container(
                          height: 34,
                          padding: const EdgeInsets.symmetric(horizontal: 10),
                          decoration: BoxDecoration(
                            borderRadius: BorderRadius.circular(
                              RLTokens.radiusSm,
                            ),
                            border: Border.all(color: RLTokens.borderSubtle),
                          ),
                          alignment: Alignment.center,
                          child: Text(
                            versionLabel,
                            style: const TextStyle(
                              color: RLTokens.textMuted,
                              fontSize: 10.5,
                              fontWeight: FontWeight.w700,
                              letterSpacing: 0.7,
                              fontFeatures: [FontFeature.tabularFigures()],
                            ),
                          ),
                        ),
                      ),
                    ),
                  ],

                  const SizedBox(width: 6),
                  Tooltip(
                    message: 'Discord Community',
                    child: ScaleTap(
                      onTap: onDiscordTap,
                      semanticLabel: 'Open Discord Community',
                      focusBorderRadius: RLTokens.radiusSm,
                      child: Container(
                        width: 34,
                        height: 34,
                        decoration: BoxDecoration(
                          borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                          border: Border.all(color: RLTokens.borderSubtle),
                        ),
                        alignment: Alignment.center,
                        child: const Icon(
                          Icons.forum_outlined,
                          color: RLTokens.textSecondary,
                          size: 16,
                        ),
                      ),
                    ),
                  ),
                ],
              ),
            ),
          );
        },
      ),
    );
  }
}

class _TopTabPill extends StatefulWidget {
  final TopNavItem item;
  final bool active;
  final bool compact;
  final VoidCallback onTap;

  const _TopTabPill({
    required this.item,
    required this.active,
    required this.compact,
    required this.onTap,
  });

  @override
  State<_TopTabPill> createState() => _TopTabPillState();
}

class _TopTabPillState extends State<_TopTabPill> {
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

    return Semantics(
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
          child: AnimatedContainer(
            duration: const Duration(milliseconds: 120),
            curve: Curves.easeOutCubic,
            height: 38,
            padding: EdgeInsets.symmetric(
              horizontal: widget.compact ? 11 : 14,
            ),
            decoration: BoxDecoration(
              color: active
                  ? RLTokens.accentSoft
                  : (_hovered ? RLTokens.surfaceHover : Colors.transparent),
              borderRadius: BorderRadius.circular(RLTokens.radiusSm),
              border: Border.all(
                color: _focused
                    ? RLTokens.borderFocus
                    : (active ? RLTokens.borderActive : Colors.transparent),
                width: 1.0,
              ),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: [
                Stack(
                  clipBehavior: Clip.none,
                  children: [
                    Icon(
                      widget.item.icon,
                      size: 16,
                      color: active
                          ? RLTokens.accent
                          : (_hovered
                              ? RLTokens.textPrimary
                              : RLTokens.textMuted),
                    ),
                    if (widget.item.hasAlertDot)
                      Positioned(
                        top: -2,
                        right: -3,
                        child: Container(
                          width: 6,
                          height: 6,
                          decoration: const BoxDecoration(
                            color: RLTokens.statusDanger,
                            shape: BoxShape.circle,
                          ),
                        ),
                      ),
                  ],
                ),
                const SizedBox(width: 7),
                Text(
                  widget.item.label,
                  style: TextStyle(
                    fontSize: 11.5,
                    fontWeight: active ? FontWeight.w800 : FontWeight.w600,
                    letterSpacing: 0.7,
                    color: active
                        ? RLTokens.textPrimary
                        : (_hovered
                            ? RLTokens.textPrimary
                            : RLTokens.textSecondary),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

/// Clean segmented selector with sapphire active pill and hover feedback.
class CleanSegmented<T> extends StatelessWidget {
  final List<T> options;
  final T selected;
  final String Function(T) labelBuilder;
  final ValueChanged<T> onChanged;

  const CleanSegmented({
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
      padding: const EdgeInsets.all(4),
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
          duration: const Duration(milliseconds: 120),
          curve: Curves.easeOutCubic,
          decoration: BoxDecoration(
            color: widget.active
                ? RLTokens.accent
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
                  ? RLTokens.textOnAccent
                  : (_hovered ? RLTokens.textPrimary : RLTokens.textSecondary),
            ),
          ),
        ),
      ),
    );
  }
}

/// GPU-friendly full-bleed loading screen (no BackdropFilter, RepaintBoundary isolated).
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
  late final Animation<double> _scaleAnim;

  @override
  void initState() {
    super.initState();
    _pulse = AnimationController(
      vsync: this,
      duration: const Duration(milliseconds: 1800),
    )..repeat(reverse: true);
    _scaleAnim = Tween<double>(begin: 0.985, end: 1.015).animate(
      CurvedAnimation(parent: _pulse, curve: Curves.easeInOutSine),
    );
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
      width: 92,
      height: 92,
      child: Image.asset(
        'assets/images/rl_logo.png',
        fit: BoxFit.contain,
        gaplessPlayback: true,
        errorBuilder: (_, _, _) => Container(
          decoration: BoxDecoration(
            color: RLTokens.bgElevated,
            borderRadius: BorderRadius.circular(20),
            border: Border.all(color: RLTokens.borderActive),
          ),
          alignment: Alignment.center,
          child: const Text(
            'RL',
            style: TextStyle(
              color: RLTokens.accent,
              fontSize: 28,
              fontWeight: FontWeight.w900,
            ),
          ),
        ),
      ),
    );

    return RepaintBoundary(
      child: ColoredBox(
        color: const Color(0xFA0B0E14),
        child: SafeArea(
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 380),
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 28),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (reducedMotion)
                      logo
                    else
                      RepaintBoundary(
                        child: ScaleTransition(
                          scale: _scaleAnim,
                          child: logo,
                        ),
                      ),
                    const SizedBox(height: 20),
                    Text(
                      widget.eyebrow,
                      textAlign: TextAlign.center,
                      style: const TextStyle(
                        color: RLTokens.accent,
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
                    const SizedBox(height: 24),
                    ClipRRect(
                      borderRadius: BorderRadius.circular(2),
                      child: widget.progress != null
                          ? TweenAnimationBuilder<double>(
                              tween: Tween<double>(
                                end: widget.progress!.clamp(0.0, 1.0),
                              ),
                              duration: const Duration(milliseconds: 260),
                              curve: Curves.easeOutCubic,
                              builder: (context, val, _) =>
                                  LinearProgressIndicator(
                                value: val,
                                minHeight: 2.5,
                                backgroundColor: const Color(0x1FFFFFFF),
                                valueColor: const AlwaysStoppedAnimation<Color>(
                                  RLTokens.accent,
                                ),
                              ),
                            )
                          : const LinearProgressIndicator(
                              minHeight: 2.5,
                              backgroundColor: Color(0x1FFFFFFF),
                              valueColor: AlwaysStoppedAnimation<Color>(
                                RLTokens.accent,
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
                          padding: const EdgeInsets.symmetric(horizontal: 18),
                          decoration: BoxDecoration(
                            color: const Color(0x14FFFFFF),
                            borderRadius: BorderRadius.circular(
                              RLTokens.radiusSm,
                            ),
                            border: Border.all(color: RLTokens.borderSubtle),
                          ),
                          alignment: Alignment.center,
                          child: const Text(
                            'HIDE',
                            style: TextStyle(
                              color: RLTokens.textSecondary,
                              fontSize: 11,
                              fontWeight: FontWeight.w700,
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
