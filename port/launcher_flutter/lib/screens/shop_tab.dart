import 'package:material_ui/material_ui.dart';
import '../bridge/launcher_bridge.dart';
import '../theme/rl_tokens.dart';
import '../widgets/glass_widgets.dart';

class _StoreOffer {
  final String title;
  final String subtitle;
  final String price;
  final String tag;
  final IconData icon;
  final List<String> perks;

  const _StoreOffer({
    required this.title,
    required this.subtitle,
    required this.price,
    required this.tag,
    required this.icon,
    required this.perks,
  });
}

/// Asymmetric 58/42 Store Showcase using a single calibrated amber accent.
class ShopTab extends StatefulWidget {
  const ShopTab({super.key});

  @override
  State<ShopTab> createState() => _ShopTabState();
}

class _ShopTabState extends State<ShopTab> {
  int _selected = 0;

  static const List<_StoreOffer> _offers = [
    _StoreOffer(
      title: 'VIP DIAMOND',
      subtitle: '30 days of priority queue, double payday, and extended garage space.',
      price: '\$9.99',
      tag: 'MOST POPULAR',
      icon: Icons.diamond_outlined,
      perks: [
        '2x Payday & Job Earnings Multiplier',
        'Custom Colored Name & Global Chat Tag',
        '+3 Extra Vehicle Garage Slots',
        'Priority Server Queue Access',
      ],
    ),
    _StoreOffer(
      title: 'STARTER PACK',
      subtitle: 'Immediate cash reserve, vehicle voucher, and starter wardrobe.',
      price: '\$4.99',
      tag: 'BEST VALUE',
      icon: Icons.directions_car_outlined,
      perks: [
        '\$250,000 In-Game Cash Bonus',
        'Starter Sports Car Dealership Voucher',
        'Custom Phone & Exclusive Outfit Set',
        '7 Days VIP Silver Included',
      ],
    ),
    _StoreOffer(
      title: '1,200 RL COINS',
      subtitle: 'Account-bound store balance for skins, outfits, and custom plates.',
      price: '\$12.00',
      tag: '+20% BONUS',
      icon: Icons.toll_outlined,
      perks: [
        'Unlock Custom Weapon Skins & KillFX',
        'Exclusive Outfits & Accessories',
        'Custom License Plates & Tuning',
        'Balance Never Expires on Account',
      ],
    ),
  ];

  @override
  Widget build(BuildContext context) {
    final active = _offers[_selected];

    return Padding(
      padding: const EdgeInsets.fromLTRB(24, 12, 24, 20),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          const Text(
            'OFFICIAL STORE',
            style: TextStyle(
              color: RLTokens.accentGold,
              fontSize: 10.5,
              fontWeight: FontWeight.w800,
              letterSpacing: 1.8,
            ),
          ),
          const SizedBox(height: 2),
          const Text(
            'FEATURED PACKAGES',
            style: TextStyle(
              color: RLTokens.textPrimary,
              fontSize: 21,
              fontWeight: FontWeight.w900,
              letterSpacing: -0.3,
            ),
          ),
          const SizedBox(height: 12),

          Expanded(
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                // Left (58%): Elevated Spotlight Panel
                Expanded(
                  flex: 58,
                  child: EditorialPanel(
                    elevated: true,
                    padding: const EdgeInsets.all(20),
                    borderRadius: RLTokens.radiusMd,
                    color: RLTokens.surfaceElevated,
                    borderColor: RLTokens.borderActive,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Row(
                          children: [
                            Container(
                              padding: const EdgeInsets.symmetric(
                                horizontal: 9,
                                vertical: 4,
                              ),
                              decoration: BoxDecoration(
                                color: RLTokens.accentGoldSoft,
                                borderRadius: BorderRadius.circular(4),
                                border: Border.all(
                                  color: RLTokens.accentGoldMuted,
                                  width: 0.8,
                                ),
                              ),
                              child: Text(
                                active.tag,
                                style: const TextStyle(
                                  color: RLTokens.accentGold,
                                  fontSize: 10,
                                  fontWeight: FontWeight.w800,
                                  letterSpacing: 1.0,
                                ),
                              ),
                            ),
                            const Spacer(),
                            Icon(
                              active.icon,
                              color: RLTokens.accentGold,
                              size: 24,
                            ),
                          ],
                        ),
                        const SizedBox(height: 12),
                        Text(
                          active.title,
                          style: const TextStyle(
                            color: RLTokens.textPrimary,
                            fontSize: 23,
                            fontWeight: FontWeight.w900,
                            letterSpacing: -0.4,
                          ),
                        ),
                        const SizedBox(height: 4),
                        Text(
                          active.subtitle,
                          maxLines: 2,
                          overflow: TextOverflow.ellipsis,
                          style: const TextStyle(
                            color: RLTokens.textSecondary,
                            fontSize: 12.5,
                            height: 1.4,
                          ),
                        ),
                        const SizedBox(height: 14),
                        const Divider(height: 1, color: RLTokens.borderSubtle),
                        const SizedBox(height: 12),
                        ...active.perks.map(
                          (p) => Padding(
                            padding: const EdgeInsets.only(bottom: 7),
                            child: Row(
                              children: [
                                const Icon(
                                  Icons.check_rounded,
                                  color: RLTokens.accentGold,
                                  size: 16,
                                ),
                                const SizedBox(width: 9),
                                Expanded(
                                  child: Text(
                                    p,
                                    maxLines: 1,
                                    overflow: TextOverflow.ellipsis,
                                    style: const TextStyle(
                                      color: RLTokens.textPrimary,
                                      fontSize: 12.5,
                                      fontWeight: FontWeight.w600,
                                    ),
                                  ),
                                ),
                              ],
                            ),
                          ),
                        ),
                        const Spacer(),
                        Row(
                          crossAxisAlignment: CrossAxisAlignment.center,
                          children: [
                            Text(
                              active.price,
                              style: const TextStyle(
                                color: RLTokens.textPrimary,
                                fontSize: 26,
                                fontWeight: FontWeight.w900,
                                fontFeatures: [FontFeature.tabularFigures()],
                              ),
                            ),
                            const Spacer(),
                            ScaleTap(
                              onTap: () => LauncherBridge.instance
                                  .openUrl('https://discord.gg/realliferoleplay'),
                              semanticLabel: 'Purchase ${active.title}',
                              child: Container(
                                height: RLTokens.minTouchTarget,
                                padding: const EdgeInsets.symmetric(horizontal: 22),
                                decoration: BoxDecoration(
                                  color: RLTokens.ctaSurface,
                                  borderRadius: BorderRadius.circular(RLTokens.radiusSm),
                                ),
                                alignment: Alignment.center,
                                child: const Text(
                                  'GET PACKAGE',
                                  style: TextStyle(
                                    color: RLTokens.textOnLight,
                                    fontSize: 12,
                                    fontWeight: FontWeight.w900,
                                    letterSpacing: 1.0,
                                  ),
                                ),
                              ),
                            ),
                          ],
                        ),
                      ],
                    ),
                  ),
                ),

                const SizedBox(width: 14),

                // Right (42%): Hairline-Structured Selector Stack
                Expanded(
                  flex: 42,
                  child: Column(
                    children: List.generate(_offers.length, (i) {
                      final item = _offers[i];
                      final isSel = i == _selected;
                      return Expanded(
                        child: Padding(
                          padding: EdgeInsets.only(
                            bottom: i < _offers.length - 1 ? 10 : 0,
                          ),
                          child: ScaleTap(
                            onTap: () => setState(() => _selected = i),
                            semanticLabel: 'Select ${item.title}, ${item.price}',
                            child: EditorialPanel(
                              padding: const EdgeInsets.symmetric(
                                horizontal: 14,
                                vertical: 10,
                              ),
                              borderRadius: RLTokens.radiusMd,
                              color: isSel
                                  ? RLTokens.surfaceElevated
                                  : RLTokens.surfaceCard,
                              borderColor: isSel
                                  ? RLTokens.borderActive
                                  : RLTokens.borderSubtle,
                              child: Row(
                                children: [
                                  AnimatedContainer(
                                    duration: RLTokens.fast,
                                    width: 3,
                                    height: isSel ? 28 : 0,
                                    margin: const EdgeInsets.only(right: 10),
                                    decoration: BoxDecoration(
                                      color: RLTokens.accentGold,
                                      borderRadius: BorderRadius.circular(2),
                                    ),
                                  ),
                                  Container(
                                    width: 38,
                                    height: 38,
                                    decoration: BoxDecoration(
                                      color: isSel
                                          ? RLTokens.accentGoldSoft
                                          : const Color(0x14FFFFFF),
                                      borderRadius: BorderRadius.circular(9),
                                      border: Border.all(
                                        color: isSel
                                            ? RLTokens.accentGoldMuted
                                            : RLTokens.borderSubtle,
                                      ),
                                    ),
                                    alignment: Alignment.center,
                                    child: Icon(
                                      item.icon,
                                      color: isSel
                                          ? RLTokens.accentGold
                                          : RLTokens.textSecondary,
                                      size: 19,
                                    ),
                                  ),
                                  const SizedBox(width: 12),
                                  Expanded(
                                    child: Column(
                                      mainAxisAlignment: MainAxisAlignment.center,
                                      crossAxisAlignment: CrossAxisAlignment.start,
                                      children: [
                                        Text(
                                          item.title,
                                          maxLines: 1,
                                          overflow: TextOverflow.ellipsis,
                                          style: const TextStyle(
                                            color: RLTokens.textPrimary,
                                            fontSize: 13.5,
                                            fontWeight: FontWeight.w800,
                                          ),
                                        ),
                                        const SizedBox(height: 2),
                                        Text(
                                          item.tag,
                                          style: TextStyle(
                                            color: isSel
                                                ? RLTokens.accentGold
                                                : RLTokens.textMuted,
                                            fontSize: 10,
                                            fontWeight: FontWeight.w700,
                                            letterSpacing: 0.7,
                                          ),
                                        ),
                                      ],
                                    ),
                                  ),
                                  Text(
                                    item.price,
                                    style: const TextStyle(
                                      color: RLTokens.textPrimary,
                                      fontSize: 15,
                                      fontWeight: FontWeight.w800,
                                      fontFeatures: [FontFeature.tabularFigures()],
                                    ),
                                  ),
                                ],
                              ),
                            ),
                          ),
                        ),
                      );
                    }),
                  ),
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
