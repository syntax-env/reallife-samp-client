# 2026-11-29: DWARF of five Core units and PedModelInfo

**Done.** `Crime`, `FileMgr`, `Profile`, `Timer`, `ps2keyboard` and `PedModelInfo`, bytes unchanged on both
architectures:

- `CTimer::Resume` returns early twice and keeps `uint64 time` at function scope (the original's line 419; a
  64-bit value, so no location in either).
- `CProfile::ShowResults` ends at the original's line 214 with nothing after the loop but two locals, `fTime` (no
  location) and `nYPos` (`const 0`): the rest is compiled out of this build. Ours declares the two after the loop.
- Initialisers at the declaration: `CFileMgr::OpenFile`'s `type = OSFAT_Read` (then `OSFAT_Write` for `"w"`),
  `CPedModelInfo::AnimatePedColModelSkinned*`'s `nBone = -1`, `CCrime::ReportCrime`'s `bPoliceDontCare = false`
  (no `else`) and `pPlayerPed`, whose `Int32 PedType` is the original's typedef.
- `CPCKeyboard::KeyToAscii` returns its `asciiKey = 0`.

**Left** (in these and the rest of this agent's units): `CAccidentManager::ReportAccident`'s `const CAccident &`
(ours writes through it), `CFireManager::StartFire`'s listing order, `CFileLoader::LoadCollisionModelVer3`'s
`pAllocedData` (the `#line` limitation its comment explains), `CEntity::CreateEffects`' moved `CVector`
constructor, `LoadHandlingData`'s `token` (spilled in the original), `CPad::GetSteeringUpDown`'s
`nAccelerometerModifier`, `CBaseModelInfo::Get2dEffect`'s `pEff` (`r0+0x4` against `r0`), the seven HID joysticks'
`FindUVsFromMapping` (`nCellX` never in a register in the original although the A/B/X/Y case copies the button id),
`CMenuSystem::CreateNewMenu`'s `this_menu_id` (`= 0` and then `NumMenusInUse()` gives its `const 0` but loses a
line-0 row), `MobileSettings::Initialize`'s `resPercent`, `CTapEffect::Draw`'s `fAlpha`, `CWidgetRegionHydraulics`'
two flags and `CWidgetRegionDriveHybrid`'s speed.
