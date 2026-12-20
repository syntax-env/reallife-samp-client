# 2026-11-05: arm64, ControllerConfig links (#1848)

**Done:** `Core/ControllerConfig.cpp` goes from 56/58 to 58/58 on arm64, stays 58/58 on armv7, and links from source
(row removed from `config/nonmatching-arm64.csv`). `make` and `make ARCH=arm64` are identical. No FAKEMATCH.

- `CControllerConfigManager::LoadSettings`: the DWARF's `FileIsValid = const 1` is the flag's initialiser, not an
  unused constant: `bool FileIsValid = true`, cleared when `strncmp` says the file is empty, with `Seek` and
  `ReadEndian` in the `else`, and one test `if (FileIsValid && SettingsVersionNumber >= 8)`. That is what the line
  table's depths and the `cmp`'s `&&` column said: the first try matched every byte and the DWARF
  (`docs/symptoms/arm64-second-sxtw-is-a-flag-still-true-on-the-skipped-path.md`). The earlier leads (PRE of the load
  in JumpThreading, moving the test) were looking at the symptom.
- `GetControllerSettingTextKeyBoard`: the IR lead (GEP before the memset) was right, but no pass hoists there. The
  pre-RA trace shows why the order matters: `src_ls_rr_sort` compares IR orders around the call (the export of the
  GEP against the memset). The memset's row 3947:16 is the `=` of `ActionText[0] = 0;` one tab deep, not the loop's
  body, so that store exists, and MemCpyOpt merges it with LoopIdiom's memset and places the new memset where its scan
  stopped: at the load, after the GEP. `int i` moves to function scope, `AsciiText[1] = 0;` follows `AsciiText[0]`
  (the DWARF's `AsciiText` location is `piece 1, const 0, piece 1`)
  (`docs/symptoms/arm64-call-after-the-address-is-a-store-merged-into-a-memset.md`).

**Learned:** a `const` in `tools/locals.py` for a variable that's assigned is its first dbg.value, so it can give the
initialiser. Before searching for a pass that moves an instruction, list which passes create it: MemCpyOpt places a
memset at the end of its scan.

**Unconfirmed:** two columns: `FileIsValid &&` is 148:18 at the original's indent against its 148:19, and the original's
`cmp` at 3955:70 against ours at the condition's start (`ConfigurationForAction...` on that line). Neither changes any
byte or `tools/dwcmp.py`'s comparison. `for (i = 1; ...)` gives the same bytes; `i = 0` is what the DWARF's `const 0`
gives.

**Next:** nothing left for #1848.
