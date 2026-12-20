# 2026-11-30: ScanForCollisionEvents' third fHitSpeed arm from the PC executable (#1126)

**Done.** `CCollisionEventScanner::ScanForCollisionEvents` (`src/Code/Peds/PedIntelligence.cpp`) no longer needs a
stand-in in the player's `fHitSpeed` chain. The PC 1.0 executable (`gta_sa.exe`, `0x604500`) still has the code
that clang removed from the third arm (`0x604886`-`0x6048db`). After the `DotProduct` (`call 0x40fdb0`, its result
kept in `[esp+0x20]`), it runs three tests:

- `fVehicleSpeedSqr > 0.01f`: `[esp+0x10]` is the `MagnitudeSqr` result stored at `0x6045b4`, and `0x86cd7c` holds
  0.01;
- `fHitSpeed < 0.1f`, against `0x858b1c`;
- `DotProduct(GetRight(), ped.GetMatrix().GetForward()) < 0.0f`: the vehicle matrix in `ebp`, `[esi+0x14] + 0x10`,
  compared against 0.0 at `0x858b50`.

Its body is a dead store of `&pVehicle->m_vecMoveSpeed` to a stack slot. Those tests, written with an empty body in
place of the bare `MagnitudeSqr()` call, match both builds (armv7 2888/2888, arm64 3176/3176). `make` and
`make ARCH=arm64` are identical. `cuenums --brief` and `dwcmp -a --loclists --inlined --scopes` give the same output
as on main.

**Learned.** Clang leaves no code or rows for the tests, but the dead inline calls are what stop SimplifyCFG sinking
the arms' z term (`docs/symptoms/dead-inline-call-stops-simplifycfg-sinking.md`), as the stand-in did. MSVC 7 keeps
the tests, so the PC binary can give the statement where Android's DWARF only shows free lines (3354-3358).

**Next.** The body is still unknown. On Android it leaves nothing, and on PC it is only a pointer stored to a dead
slot.
