# Live values with no location are threaded phis

Family: 4.11

**Symptom:** the original's DWARF lists a local with no location at all although its value is live in a register
(`tools/dwcmp.py --loclists`: original `-`, ours `=0 =1` or `const=0`), or without the constant range ours has
(original `d0`, ours `=0 d0`). Ours initialises it at the declaration and assigns it in an `if`.

**Try:** shapes whose `dbg.value` is lost in a phi or a speculated block. A bool from an `&&` chain,
`bool bTargetPedInVehicle = m_pTargetPed && m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle;
if (bTargetPedInVehicle) {...}`, with its partner `bool bColl;` left uninitialised and set in the `if`
(`CTaskComplexKillPedOnFootArmed::LineOfSightClearForAttack`; the declaration lines 7711/7712 agree). An
uninitialised `float fMoveLength, fRealMoveLength;` set in both arms, `else { fMoveLength = 0.0f; ... }`, instead
of `= 0.0f` at the declaration (`CTaskSimpleUseGun::SetMoveAnim`: the else arm becomes a select and its constants
leave no range; the DWARF's order fMoveLength, fRealMoveLength then follows the first assignment). Defaults set
before an `if` and overridden in it give the original's `=10000 =5000 r0` (`nTimePeriod = 10000;` ...
`if (...) nTimePeriod = 5000;`) where an if/else gives `=5000 r0`. Bytes were the same each time.
