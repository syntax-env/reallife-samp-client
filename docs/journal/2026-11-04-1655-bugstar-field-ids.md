# 2026-11-04: the Bugstar field and message ids from the DWARF (#323)

**Done**

- `bugstarinterface.h` now has the DWARF's two anonymous file-scope enums: the message ids (`bugstarinterface.h:6`,
  `MSG_BUG` 0 and `MSG_USER` 1000) and the field ids (`bugstarinterface.h:13`, `BUG_ASSIGNED_TO` 0 to
  `BUG_CUSTOMFIELDS` 17).
- `BugstarInterface.cpp`: each `CBug` setter's `SetField` id is named for the field it writes: `SetOwner`
  `BUG_ASSIGNED_TO`, `SetSeverity` `BUG_SEVERITY`, `SetSummary` `BUG_SHORT_DESC`, `SetProduct` `BUG_PRODUCT`,
  `SetPlatform` `BUG_REP_PLATFORM`, `SetVersion` `BUG_VERSION`, `SetComponent` `BUG_COMPONENT`, and `BeginField`'s
  custom field `BUG_CUSTOMFIELDS`. `CreateBug` sends its bug as `MSG_BUG`.
- Checks: `make` is identical, the format check passes, and the unit compiles for arm64.

**Learned**

- Nothing else in the chunk has a DWARF name: `CreateBug`'s `SetPlatform(1)` platform number, `CBugstarPC::Init`'s
  port 3490 and `ReadConfigData`'s four config lines are plain numbers (`SetPlatform` takes an `unsigned int`, and the
  DWARF has no Bugstar platform enum). BugstarPS2.cpp is empty.

**Next**

- Nothing left to name in Code/Bugstar.
