# 2026-11-02: AddAudioEvent matches (empty cases that are dropped in two rounds)

## Done

- `CAEFrontendAudioEntity::AddAudioEvent` (#1191) matches; its row is gone from `config/nonmatching.csv`, and
  `AEFrontendAudioEntity.cpp` matches in full (6/6). The cases are now in the line table's order, with two empty
  groups the line table has room for: `case 21: ... case 26: break;` after case 46 and `case 39: break;` between
  38 and 41. The comment above the switch explains them.

## Learned

- The last literal pool follows the switch's **case list** (instruction selection walks the blocks in reverse
  post-order, which follows the switch's successor order), not the IR block order. The draft's case order was the
  original's case list, not its block order; the block order is the line table's, which is what gave case 50's
  request setup its schedule (the row's difference).
- The case list came from `removeCase` (4.1) in two rounds. A lone `case 39: break;` points at the switch's exit
  (the default, there being no `default:`) and is dropped when SimplifyCFG first visits the switch: 51, the last case,
  takes its slot. The stacked `case 21: ... case 26:` labels share an empty block; once SimplifyCFG has folded it into
  the exit, the next visit drops the six labels, which take 50, 49, 48, 47, 101 and 45 in turn. Six separate labels
  would all go in the first round (checked: 5/6). New symptom file:
  `docs/symptoms/stacked-empty-labels-dropped-after-lone-ones.md`.
- The values are evidence-backed only as far as the jump table goes: 21-26 and 39 are exactly the table's default
  values below 52, and both gaps in the line table fit (589-593 exactly, 315-328 with four lines to spare).
