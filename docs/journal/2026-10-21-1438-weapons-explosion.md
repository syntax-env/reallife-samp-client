# 2026-10-23: Code/Weapons Explosion.cpp from source (#197)

**Done**

- `src/Code/Weapons/Explosion.cpp` matches (14/14, with `m_ExplosionAudioEntity`'s static initialiser);
  `explosion.h` has the whole class.
- `CHaptics::PlayEffect`'s body corrected: `playBuiltinEffect(level, effectIndex, 115, 20)`. Every earlier copy
  passed 2 then 20, so the header guessed the 20 was the parameter; `AddExplosion`'s copy passes 1 and 20, so the 20
  is the constant. `wip/Code/Event/Events.cpp`'s call is now `PlayEffect(2, 101)`.
- `CAEExplosionAudioEntity`'s constructor and destructor are inline (the original has no out-of-line copies; the
  static initialiser has the constructor's body and registers `~CAEAudioEntity`).
- `g_InterestingEvents` declared in `PedIntelligence.h`.

**Learned**

- `CWorld::TriggerExplosion` takes the exploding entity before the owner; a swapped pair only showed up as a register
  allocation difference all through `AddExplosion` (the owner and the exploding entity traded places between a
  register and a stack slot).
- New symptoms: `docs/symptoms/flag-select-constant-polarity.md`,
  `docs/symptoms/member-vector-copy-before-switch.md`, `docs/symptoms/loop-constants-register-order.md`.
- `CExplosion::ClearAllExplosions` indexes its inner fuel loop's explosion with the fuel index (`gaExplosion[i]`
  with the inner `i`), so it only clears explosion 0's first, 1's second and 2's third fuel entries: the original's
  stores to `[base + 0x40]`, `[base + 0x7c + 0x4c]`, `[base + 0xf8 + 0x58]` show it.
- `AddExplosion`'s free-slot search has the same element-before-bound shape as `CShotInfo::AddShot`.

**Next**

- ProjectileInfo.cpp (the rest of #197); ShotInfo's `Update` loop layout (wip).
