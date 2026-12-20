# 2026-10-25: Audio chunk #35: four units from source (two with a nonmatching.csv function), AEPedAudioEntity to wip

**Done**
- From source: `AEFrontendAudioEntity` and `AEGlobalWeaponAudioEntity`, each with one same-size function taken from
  the original through `config/nonmatching.csv` (`AddAudioEvent`, `ServiceAmbientGunFire`); `AEPCBankLoader` and
  `AEPCTrackLoader` (no code).
- `AEPedAudioEntity` (18 of 19) waits in `wip/Code/Audio/`.
- Headers: the `SurfaceInfos_c` audio surface tests, `RpAnimBlendClumpGetAssociation` by name. `make` stays identical.

**Learned**
- `config/nonmatching.csv` can't stand in for a function whose unwind entry (`.ARM.extab`) differs: `tools/graft.py`
  refuses it (`AEPedAudioEntity::UpdateJetPack`, where register allocation saves d8-d10 against our d8-d9). Such a
  unit waits in `wip/` even when the function is the same size.
- A big switch's case order sets the literal pool's order even where the line table says otherwise: the original's
  pool gives away its IR block order (`CAEFrontendAudioEntity::AddAudioEvent`).

**Next**
- More chunks.
