# 2026-11-05: vtables.py, virtcheck.py and idiff.py -b on arm64, and both probes under wine

**Done:**

- `tools/vtables.py` crashed on `lib/arm64-v8a` (`KeyError: '.rel.dyn'`). It now reads arm64's vtables as 8-byte
  slots after the offset to top and the RTTI pointer, each from its RELA relocation (`R_AARCH64_ABS64` against the
  function's symbol, `R_AARCH64_RELATIVE` with the address in the addend: the words in the file are zero), and
  compiles the probes for arm64 (`GTASA_ARCH`, unless set). `tools/virtcheck.py` compiled its probe for armv7 whatever
  the binary: it now follows the binary too.
- Both probes failed every header under the default compiler: they `#include "/home/..."`, and `clang.exe` under wine
  takes a path without a drive letter as relative (joined to the includer's directory and each `-I`), so it isn't
  found: `vtables.py` printed `?? no layout` for every class (`-65/0 vtables match` on `TaskBasic.h`), `virtcheck.py`
  "the probe doesn't compile". A relative path from the probe's temporary directory works for most headers but
  passes `MAX_PATH` with the headers' own `../../RWMBR/...` includes (`AnimManager.h`). A header under `src/` is now
  included through `-I src`, like the units include it; any other through `-I` its own directory.
- `virtcheck.py` picked as a key function a virtual declared in the class but defined `inline` further down the header
  (`CEventAcquaintancePedHateBadlyLit::GetEventPriority`), so `Events.h`'s probe didn't compile; such virtuals are
  skipped now.
- `tools/idiff.py -b` now follows arm64's jump tables (through `switchcases.find`, as `casediff.py` does).
- `tools/switchcases.py` (and so `casediff.py` and `idiff.py -b`) missed arm64 switches that load the table entry into
  another register than the one `br` jumps through (`ldrsw x9, [x8, x9, lsl #2]; add x8, x9, x8; br x8`, as in
  `CEventHandler::ComputeSpecialResponse`): in `garages.o`, `script9.o` and `EventHandler.o` (ours and the original's),
  60 of the 76 `br`s are jump tables and 44 were found; all 60 now (the other 16 are tail calls).

**Checked:** armv7 output unchanged. `vtables.py` over the 179 `src/` headers with `virtual` with
`GTASA_CLANG=linux` (where the old include worked): identical before and after (618/625); the default `clang.exe` now
gives the same. arm64: 615/622, the same classes but `CEventPotentialWalkIntoBuilding`,
`CEventSignalAtPed` and `CEventSoundLoud`, which have no `_ZTV` in the arm64 binary (so they aren't counted). `idiff.py -n -b` and `-m -l -b`
over every function of `garages.o`, `script9.o` and `EventHandler.o`: armv7 output identical. On arm64, a case label
moved (`case 1606:` made `case 1604:` in `ProcessCommands1600To1699`) shows as `br case 1606` going elsewhere.
`virtcheck.py` on `Events.h`/`TaskBasic.h`: armv7 and arm64 both run (the `Clone`s that differ are the documented
limit: constructors the original inlined in its `.cpp`).

**Next:** the 7 armv7 vtables `vtables.py` lists as `??` (OpenAL wrappers, `FxPrim*`, `CHID*`) are classes whose
headers don't declare them dynamic; not looked at.
