# A dead assignment's inlined call is the copy GVN keeps

Family: 4.11

**Symptom:** arm64 only, registers and instructions all the same but two instructions of an address computation swap
places (`CCarCtrl::PickNextNodeToChaseCar`: `and x9, x9, #0x3ff` after `mov w14, #0xe` in ours, before it in the
original). `tools/locals.py` lists an inlined call (here `FindLinkPointer(OldLink)`, line 5959) on a line between two
statements of ours where we have no statement at all, and the locals it would feed (`OldDirX`..`NewDirY`) are listed
with no location.

**Why:** the original assigns locals it never reads there. The assignments are dead and go, but GVN keeps the first copy
of each repeated load and address computation (`ThePaths.m_pLinks[area]`, `index & 0x3ff`), so the later use (the
distance test) takes the dead statement's copy, which comes earlier in the block: in our IR it came after the other
operand's GEP, and the scheduler then placed the constant differently. An IR move of the OldLink address computation
above the NewLink coordinate GEP gave the original's bytes before the source was found.

**Try:** when the DWARF puts an inlined call on a line where we have no code, or lists locals with no location that
our function never assigns, look for the statements a sibling function has in that place (here
`PickNextNodeToFollowPath`'s four `...Dir...` assignments, at the same distance from the lane counts) and add them
even though they're unused.
