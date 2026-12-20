# 2026-11-30: TriStripFollow's `?:` tests kept as final (#1068)

**Decided (maintainer):** `TriStripFollow`'s two "is last" tests stay as `?:` conditions, and the FAKEMATCH tag is
dropped. The form is exact in bytes (both targets) and DWARF, and only the line table's columns disagree. Every
other spelling found is wrong somewhere: the per-arm assignment form is 6 bytes short on armv7 (590 against 596),
and the wave-19 `goto` form has no room in the line table for the second test (and the natural second half loses
`turnResult`'s `=0 =1` list). The source comment keeps the line-table disagreement and the mechanism.

**Learned:** the tests aren't an inline helper or a macro. The original's DWARF has one inlined call
(`TriStripGetTriEdge`, rows 607-621), and the tests' rows sit on `TriStripFollow`'s own lines, three per test.
The PC executable's `TriStripFollow` (`0x75a370`, another RenderWare revision) branches each arm to one shared block
and materialises no flag, which any of the spellings would give under MSVC 7.
