# Switch case order decides whether a merged store block is tail-duplicated

Family: 4.1

**Symptom:** arm64: the original stores several arms' results (`m_pTaskEventResponse = new ...`) through one line-0
`str` in a block that falls straight into the code after the `switch` (`if (pLeaveCar) ...`, laid out right after it);
ours keeps one `str` in each arm followed by a duplicated `cbnz`/`b` copy of that test, and the function is longer.
Merging the stores in the IR (one phi and store for all four arms) changes nothing.

**Why:** the pre-register-allocation tail duplicator only duplicates blocks that can't fall through
(`TailDuplicator::shouldTailDuplicate`: `if (!LayoutMode && TailBB.canFallThrough()) return false;`). When the merged
store block is the last block before the join (its arms are the switch's last cases), it falls through and survives;
block placement then puts the join's test and body after it. With another case last (ours had `TASK_NONE` last), the
store block ends in a branch, is duplicated into every arm, and the layout changes.

**Try:** the case order the line table gives (a case whose code has the lowest line after the `switch` comes first).
`CEventHandler::ComputeDraggedOutCarResponse`: `TASK_NONE`'s `m_pTaskEventResponse = NULL;` is at line 1241, three
lines after the `switch` (1238), so it is the first case; moving it there gives arm64's 1956 bytes, and armv7 still
matches 153/153 (#1841; found in #1809's wave-10 session but not applied there, as the maintainer held the issue).
