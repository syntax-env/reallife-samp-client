# 2026-10-20: Code/Audio, six of nine units (#33)

**Done**

- `AEAudioChannel`, `AEAudioEntity`, `AEBankLoader`, `AEMP3Decoder`, `AEMP3TrackLoader` and `OALManagement` build
  from `src/`: 80 functions, all matching. `AEMP3BankLoader`, `AEAmbienceTrackManager` and `AEAudioEnvironment` are
  left.
- Headers:
  - New `AEAudioChannel.h`, `AEBankLoader.h`, `AEMP3Decoder.h`, `AEMP3TrackLoader.h`, `OALManagement.h` and a
    partial `AESmoothFadeThread.h`.
  - `OALManagement.h` has the inline `OALBase` and `OALSource` bodies these units use.
  - Partial third-party headers: OpenAL Soft's `AL/al.h` and the game's custom `mpg123.h.in`. Their types and
    enums are from the DWARF; the prototypes are from the libraries' APIs.
  - `LIBArray.h` now has `OSArray`'s template bodies (add, remove, find, grow, shrink), reconstructed from their
    inlined copies. `LIBZipFile.h` has `ZIPFile`.
  - `CFileMgr::ReadEndian` returns the bytes read, or 0 on an error. `CAEBankLoader` uses the return value;
    no earlier user did.

**Learned**

- `new char[n]` with an `int` `n` adds a negative-size check (`cmp r0, #-1; movle r0, #-1`). The original passed
  an unsigned size (the `strlen` expression).
- A function used before its definition is emitted where it is first used, not where it is defined
  (`CAEMP3Decoder::Feed`, `CAnimBlendNode::CalcDeltasCompressed`). That ordering comes out of clang without help.
- A member store paired with the vtable store in one `strd` comes from a member assigned last in the body
  (`CAEAudioChannel`'s `oalSource`). As the first statement or in the initializer list, it stays separate.
- `(n - 1 - i) * sizeof(T)` and `(n - i - 1) * sizeof(T)` compile differently: the first gives `~i + n`
  (`0x3fffffff - i` before the shift).
- An abstract class's deleting destructor is a single `trap`, and only its base-object constructor (C2) is
  emitted.

**Next**

- The rest of #33 (`AEAudioEnvironment`, `AEAmbienceTrackManager`, `AEMP3BankLoader`), `AnimBlendUpdate` (#118).
