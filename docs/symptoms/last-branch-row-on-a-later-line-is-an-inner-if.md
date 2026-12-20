# The last branch's row on a later line is an inner if

Family: 4.11

**Symptom:** same bytes, but in a long `&&` chain the original's last conditional branch has a row on a later line
than the condition's first (and at that line's first column), where ours has it at the `if`'s condition start; or
the statements in the `if`'s body are one tab deeper than one `if` gives. Clang gives an `if`'s last branch the start
of its condition (`EmitIfStmt`'s `LexicalScope` over the condition's range); the other leaves get their parent
`&&`/`||`'s column. Nested ifs without locals leave no lexical block, so only the columns show them.

**Try:** split the chain where the row is: the terms before it stay in the outer `if`, the rest become an inner
`if` whose condition starts there. `CTaskComplexKillPedOnFoot::CreateFirstSubTask` (TaskAttack.cpp:5354:7, the
repeated `pPlayerPed` test, with `GiveWeapon` at 5358:11) and `CTaskComplexFacial::ControlSubTask` (each inner
condition one column further in: 534:6/536:7, 542:6/544:7, 571:7/573:8, 585:8/588:9) matched their rows this way,
same bytes on both builds (#2461, #2453).
