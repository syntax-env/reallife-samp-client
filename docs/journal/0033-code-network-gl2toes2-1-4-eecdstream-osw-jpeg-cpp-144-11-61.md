# 2026-10-19: Code/Network, gl2toes2 (1/4), eecdstream_osw, jpeg.cpp (#144, #11, #61, #149)

**Done**

- `Code/Network` (6 units: `NetMessages`, `NetworkPC`, `network` and the code-less `GameNet`, `NetGames` and
  `netload`), `RWMBR/SDK/gl2toes2/EmuBufferReading.cpp`, `EmuCustomShader.cpp` and `EmuDebug.cpp`,
  `Code/IOP/cdstream/eecdstream_osw.cpp` (17 functions) and `Code/jpeg/jpeg.cpp` (18 functions) build from
  source; the library is identical with 64 units from source. One PR for the four chunks, stacked on #225.
- `NetMessages.cpp`'s callback table (`CBArray`) names 42 callbacks, which needed the task classes they belong to:
  `TaskBasic.h`, `TaskJumpFall.h`, `TaskEmergencyServices.h`, `TaskSecondary.h` (vtables checked) and additions
  to `TaskCarAccessories.h`.
- New partial headers: `rq/RenderQueue.h` (its inline `QueueCommand`/`QueueData`/`ApplyQueued`), `rq/RQMatrix.h`,
  `rq/RQShader.h`, `gl2toes2/emushader.h`, `gl2toes2/emuinternal.h`, and `OSWrapper/OS_BASE/OS/OSMutex.h`,
  `OSSemaphore.h`, `OSThread.h`, more of `OSFile.h`.
- `jpeg.cpp` includes libjpeg's own `jpeglib.h`, configured for the game, from `build/thirdparty/jpeg-6b`:
  `tools/configure.py` has a per-directory `INCLUDES` table for that.
- `tools/locals.py` prints each parameter's and local's type.

**Learned**

- `eecdstream_osw.cpp`'s `pReadInfo` locals are `volatile CdStreamReadInfo *`, although neither the struct nor the
  global is volatile: that's why `CdStreamGetStatus` reads `error` twice and `CdStreamRemoveImages` keeps the inlined
  `CdStreamSync`'s unused return-value load. Hence the type in `locals.py`.
- Where a local is declared changes the code: `JPegCompressScreenToBuffer` matched only with `dest_mgr` declared
  after the three global assignments (its DWARF line, 100), not at the top.
- The order of an `||`'s operands decided the load order in `CdStreamInitThread`, and the statement order of two
  stores to unrelated globals in `emu_DebugDrawWhenBlendEnabled` (the line table had it).
- `ApplyPanelDamageToCar`'s seven nibble updates are one form, `(m & Mask) != (v & Mask)` and
  `(m & ~Mask) | (((v >> s) & 0xf) << s)`: `eor`/`tst`/`bfi`, and `and`/`bic`/`orr` for the first nibble.
- The `CdStream` thread is launched with priority 3, one past `OSTP_HIGH` (how the source spelled it is
  **unconfirmed**).

**Next**

- `gl2toes2` (2/4 to 4/4), the rest of the small chunks; `TimeCycle.cpp`, `Game.cpp`, `Main.cpp`; FAKEMATCH
  cleanups #217 and #219.
