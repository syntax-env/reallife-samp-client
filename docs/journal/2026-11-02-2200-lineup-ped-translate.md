# 2026-11-02: CTaskUtilityLineUpPedWithCar::ProcessPed matches (#1315, part)

Session: ai_2.

**Done**

- `CTaskUtilityLineUpPedWithCar::ProcessPed` (`Task/TaskCarUtils.cpp`) matches from source (4252 bytes), and its row
  leaves `config/nonmatching.csv` (TaskCarUtils.o 40/41). Both slerp branches copy the translate in one statement
  (`matNew.GetTranslate() = vecOffset;`). With the component stores, the x/y `strd` came after the z reload, and
  the r5/r8/r10 moves around GetRight's `cosf`/`sinf` calls (+0x79a, +0x7ac) went the other way. The one-line
  change fixes both.
- New symptom: `docs/symptoms/translate-member-stores-vs-vector-copy.md`.

**Learned**

- A register difference far from a store-order difference can share its cause: check the store-order fix before
  chasing the registers.
- Also tried: `SetTranslateOnly(vecOffset)`, `SetTranslateOnly(x, y, z)`, `SetTranslate(vecOffset)` (all 16 bytes
  longer), `= CVector(x, y, z)` (unchanged).

**Next**

- #1315: `CCarEnterExit::GetPositionToOpenCarDoor` (register allocation; see its row).
