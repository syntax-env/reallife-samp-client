# 2026-10-20: Code/FrontEnd WidgetListShop (#53, 7 of 8)

**Done**

- `WidgetListShop` (`CWidgetListShop` and the `SFileEntry` table it loads from `data/ShopUVs.dat`) builds from
  `src/`, 30/30 on the first compile.
- `WidgetPlayerInfo` (the HUD's clock, money, bars, weapon icon, ammo and wanted stars) is in `wip/` with 33 of 35
  functions matching. Its notes say what's left: `Draw` is 16 bytes short, so it can't be taken from the original,
  and `PassesDisplayConditions` is the same size.
- New and extended headers:
  - `WidgetListShop.h` and `WidgetPlayerInfo.h` are new, and so is `Control/darkel.h` (`CDarkel::FrenzyOnGoing`).
  - `TouchInterface.h` gains `LoadAllTextureDBs` and `UnloadAllTextureDBs`.
  - `Widget.h`'s `GetTapHoldTime` and `GetHoldEffectPeriod`, and `HoldEffect.h`'s `ExplicitRender`, are inline
    (the original has no out-of-line copies).
  - `hud.h` gains `m_ItemToFlash` and `Sprites`, `Sprite.h` gains `RenderOneXLUSprite`, `Camera.h` gains
    `gbCineyCamProcessedOnFrame`, and `rwstring.h` gains `rwstrupr`.
  - `VehicleModelInfo.h` makes `CWidgetListShop` a friend: `Draw` reads the private `ms_vehicleColourTable`
    directly. **Unconfirmed** how the original allowed that (the DWARF has no friend entries).

**Learned**

- `SFileEntry` only has trivial members, but `CRGBA` declares `~CRGBA() {}`, so the static `m_FileEntry[800]` still
  registers an (empty) array destructor with `atexit`.
- `PlayerInfo::Draw` resists every rewrite of its swipe-colour condition, because the IR comes out the same each
  time. The original's DWARF line table has columns, which pin down most of the source text of lines 138-142 (the
  ped state compared is `PED_ANSWER_MOBILE`). They also show `m_bInVehicleDontAllowWeaponChange` and
  `m_bDontAllowWeaponChange` are tested by one expression. That expression compiles to two branches (an `or` of
  compares split by the backend), which also explains the original's layout.

**Next**

- #53: `WidgetPlayerInfo` (`Draw`, `PassesDisplayConditions`).
