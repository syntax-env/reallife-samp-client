# 2026-11-30: PedGroup's early ms_groups reference, found in the PC executable (#1268)

**Done:** `CPedGroupMembership::CPedGroupMembership`'s FAKEMATCH `(void)CPedGroups::ms_groups;` is gone. The
reference is now the statement the PC executable still has in `CPedGroupMembership::AddMember`, right after
`RegisterReference`: `if (this != CPedGroups::ms_groups[0].GetGroupMembership())
CPedGroups::ms_groups[0].GetGroupMembership()->IsFollower(pPed);`, result unused. Both builds stay identical, `.bss`
keeps `ms_groups` before the six allocators, and `cuenums`/`dwcmp` show no change for `AddMember` or the constructor.

**Learned:** gta_sa.exe 1.0's `AddMember` (`0x5f6ae0`) compares `this` with `0xc09928` (`ms_groups[0]`'s
membership), then loops over its seven follower slots (`0xc0992c`-`0xc09948`) and drops the result. Visual C++ 7
kept the dead loop; clang removed it and left only the early reference, which is what ordered `.bss`. It sits in
the 426-438 line gap the issue had already pointed at.

**Next:** other cleanup issues whose evidence is code the optimiser removed may also show in the PC executable.
