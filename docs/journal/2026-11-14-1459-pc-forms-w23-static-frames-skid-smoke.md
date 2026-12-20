# PC forms, wave 23: the static-frames tests and PreRender's skid smoke flag (#2569, #2570, #2576)

## Done

Checked three of the PC build's forms against Android's binary and DWARF, on top of #2507, #2545 and #2567 (#2567's
`MagnitudeSqr` defined after `CVector`). All three adopted: `make` and `make ARCH=arm64` identical, both objects'
code unchanged on both targets (`llvm-objcopy --strip-debug` before and after compare equal), and
`tools/dwcmp.py -a --types --inlined --scopes --loclists` the same or better.

- `CAutomobile::ProcessControl` (#2569) and `CBike::ProcessControl` (#2570): `(m_vecAverageMoveSpeed.MagnitudeSqr())`
  and `(m_vecAverageTurnSpeed.MagnitudeSqr())` bracketed in the static-frames test. Measured from the condition's
  first column, the original's multiplies are at +71 (Bike.cpp:1870:78 from :7) and +72 (Automobile.cpp:5142:79),
  ours were at +69 and are now at +71; on the second line the multiply is 70 columns after the bracket on both sides
  (Automobile.cpp:5143:76, Bike.cpp:1871:77). Automobile's first line is still one character short of the original's;
  that character isn't known. The leading `&&`s and Bike's `|| bForceStatic)` at the end of the distance line can't
  be written under `.clang-format` (`BreakBeforeBinaryOperators: None`).
- `CAutomobile::PreRender` (#2576): `bDoFrontSkidSmoke` starts `false`, is set `true` when a rear wheel skids, and
  the front wheels' flag 4 is tested `bDoFrontSkidSmoke == false`. Same code; dwcmp's `loc! bDoFrontSkidSmoke`
  (original `=0 =1`, ours `=1 =0`) is gone. `!bDoFrontSkidSmoke` instead of `== false` makes PreRender 16 bytes
  longer (7768 against 7752), which is what the old comment had found.

## Learned

- `GetDamageImpulseMagnitude() > 0.0f && ...` is 2 columns shorter in the original than ours in
  `CAutomobile::ProcessControl`: on Automobile.cpp:5122 and 5337 the `&&` is 33 columns after the condition's own row
  (7 and 6) against our 35, and 5018 and 5145 fit the same if laid out as the issue has them. On 5337 the second comparison, `m_vecDamageNormal.z > 0.1f`, keeps the spaced ` > ` (the `z` load
  at 60, the compare at 62). The original does inline `CPhysical::GetDamageImpulseMagnitude` there, so the call is
  as ours; the 2 characters are in ` > 0.0f ` (`> 0.` or `>0.0f`, say). The DWARF has no call columns to tell.

## Next

- The `> 0.0f` text above (#2569's last item): a candidate that gives the same bytes and those columns on both
  builds, **unconfirmed**.
