# PC forms, wave 23: pathfind and script audio (#2580, #2581)

## Done

Both issues tried in Android's source and decided on Android's binary (both builds identical,
`dwcmp -a --types --inlined --scopes --loclists` and `lines.py --cols` before and after):

- **#2580 `CPathFind::FindNextNodeWandering`**: adopted `if (*pResultNode == OriginalNode) { if
  (OriginalNode.IsEmpty() || !IsRegionLoaded(OriginalNode)) return; ...`. The original's DWARF has `IsEmpty` and
  `IsRegionLoaded` both inlined at line 2518 inside the block that declares `pSourceNode`, and the `==` at 2516.
  Same bytes; `dwcmp`'s `calls-moved: CNodeAddress::operator==` is gone (the `== ... && !IsEmpty()` put both on one
  line), and the IsEmpty compare's row now has the `if`'s condition column (738:9, the original's 2516:6) instead of
  the `&&` operand's (738:38).
- **#2581 `CAEScriptAudioEntity::ProcessMissionAudioEvent`**: moved cases 1131 (before 1145), 1130 (after 1101), 1128
  (before 1129) and 1108 (before 1109). Checked each case's block from the original's `tbh` table at 3a5136 and its
  first row: 754, 795, 834 and 942, as the issue says. Same bytes on both builds (the case order in the source
  doesn't reach the jump table or the block layout here). Pairing every row of ours with the original's by offset,
  our line order went from 120 inversions to 2, both inside the mesh gate cases' argument lists (pre-existing, not
  case order). The remaining out-of-order cases are tail-merged blocks (1036/1154/1166, 1009/1148) and 1114/1119,
  which share one block, as the issue says.

## Learned

- `tools/switchcases.py` doesn't find this function's `tbh` switch ("no jump-table switch found"); reading the
  halfword table at the `tbh` directly (target = table + 2 * entry, index = Event - 0x68) and taking each target's
  first non-zero row of the unit's file gives the original's case order.

## Next

- PC's PR (gtasa-pc-matching#2476) also puts 1114/1119 ahead of 1028 and 1166 as a case of its own after 1165;
  not in #2581, so not tried here. On Android, 1166 is tail-merged with 1036/1154 (can't tell), and 1114/1119 share
  one block whose first row is line 1096, ahead of 1028's (1142) while ours sit near the end: **unconfirmed** whether
  that row is the cases' own; check with `lines.py --cols` on that block (3a5a2c) before moving them.
