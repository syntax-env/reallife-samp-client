# A line-0 field load is an inline accessor with two equal arms

Family: 4.4

**Symptom:** a load of a member (here `pAnimSeq->m_pKeyFrames`, passed to a call) has no line in the original (a
line-0 row, or the row before it continued) where ours has the statement's line, and the original's DWARF has no
inlined call there. Sometimes a `cmp r0, #0; bne` near it where ours has `cbnz`. A column check helps: the
arguments after it start a few characters later than the plain member access allows (here `&pAnimSeq->GetKeyFrame(0)`
is three characters longer than `pAnimSeq->m_pKeyFrames`, and the compressed cases' `GetCompressedKeyFrame` ten
more).

**Try:** the header's inline accessor whose arms read the same field (`GetKeyFrame(0)` is `m_pKeyFrames + 0 *
size` in both arms of a has-translation test). SimplifyCFG hoists the two loads out of the inline's `if` with a merged
location, which is empty for different lines, and the test folds away, so no instruction keeps the inline's scope and
it leaves no DWARF. Its folded-away constant `dbg.value`s (the `flag` and `i` parameters) can still land between a
compare and its branch, which stops ARMConstantIslands from making a `cbnz`. `CAnimManager::LoadAnimFile` (#1085: this
replaced a no-code `bFirstNode = false;` FAKEMATCH and fixed 8 of its 16 line-0 rows).
