# 2026-10-24: Code/FrontEnd HID, cloud saves and hold effect from source (#48)

**Done**

- All 13 units of the chunk build from `src/`: `CloudSaves.cpp`, `HIDJoystick.cpp` and its nine controller variants,
  `HIDKeyboardPC.cpp` and `HoldEffect.cpp`. `CHoldEffect::SetVertices` is in `config/nonmatching.csv` (same size, a
  prologue's pointer increments in another order; its inlined copy in `Draw` matches).
- Headers: `HIDJoystick.h`, the variants', `HIDKeyboard.h`, `HIDKeyboardPC.h`, `Telemetry.h` (the inline
  `getUnixTime`), the Social Club `ScCloud.h` (`cloudMod` and the C cloud functions, whose exact types are
  unconfirmed), `CGenericGameStorage::GetSlot` (inline), `CHoldEffect::Update` (inline, empty) and `~CHID`,
  `~CHIDJoystick`, `~CHIDKeyboard` inline (an out-of-line `~CHID` made the derived destructors tail-call it).

**Learned**

- Three new symptoms: `named-local-for-call-result`, `loop-invariant-added-at-use` and
  `loop-invariant-attributed-to-earlier-line`.
- The controller variants are each a constructor of `AddMapping` calls and a `FindUVsFromMapping` switch over a
  sprite sheet's cells; they're regular enough to generate from the disassembly.

**Next**

- Another chunk.
