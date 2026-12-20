# Code/Control: curves and darkel from source (part of #86)

## Done

- `src/Code/Control/curves.cpp`: 4 of 6 functions match. `CalcSpeedScaleFactor` and `CalcCurvePoint` are the same
  size with one register or operand-order swap each (`config/nonmatching.csv`).
- `src/Code/Control/darkel.cpp`: 18 of 19 functions match. `DealWithWeaponChangeAtEndOfFrenzy` is the same size and
  differs in a select (`config/nonmatching.csv`).
- Headers:
  - `curves.h` and `darkel.h` from the reference.
  - `Collision.h`: `DistToMathematicalLine2D`.
  - `Stats.h`: `DecrementStat`, `DisplayScriptStatUpdateMessage` and `PedsKilledOfThisType`.
  - `gangwars.h`: `AddKillToProvocation`.
  - `population.h`: `m_AllRandomPedsThisType`.
- `conversations.cpp`, the chunk's third unit, isn't done yet.

## Learned

- Four new symptoms:
  - `docs/symptoms/two-compares-folded-into-range.md`.
  - `docs/symptoms/condition-retested-after-known-path.md`.
  - `docs/symptoms/switch-dead-compare-before-branch.md`.
  - `docs/symptoms/zero-on-one-path-initialise-at-declaration.md`.
- `CDarkel::Status` values from the code:
  - 0: no frenzy.
  - 1: running.
  - 2: passed.
  - 3: failed.
  - 4: the two-player version.
  - No enum in the DWARF; `darkel.cpp` uses the numbers.
- `CDarkel::CheckDamagedWeaponType`'s inlined copy in `RegisterKillByPlayer` came out right as soon as the
  logic was. The out-of-line copy needed the original's exact switch case lists.
- A frenzy's kill counts use model indices up to 400 (`FindTotalPedsKilledByPlayer`), and `RegisteredKills` has
  800 entries.

## Next

- `conversations.cpp` for #86.
