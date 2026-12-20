# Android NDK r15c for Windows: clang.exe, its builtin headers and libgcc.a (vendored binaries)

The original was compiled by the Windows NDK r15c's clang (`tools/cc.sh` runs `clang.exe` under wine) and linked
against its `libgcc.a` (`tools/split.py`). See `docs/toolchain.md#the-windows-host` and `docs/source-layout.md`.

- **Archive:** <https://dl.google.com/android/repository/android-ndk-r15c-windows-x86_64.zip> (850 MB; the files were
  taken out of it with HTTP range reads, `tools/zipmember.py`, each checked against the archive's CRC).
- **Files**, in the NDK's layout (`llvm/` is the archive's `android-ndk-r15c/toolchains/llvm/prebuilt/windows-x86_64/`,
  so `clang.exe` finds its builtin headers as its own resource directory):

  | Here | Archive member (under `android-ndk-r15c/`) | sha256 |
  |---|---|---|
  | `llvm/bin/clang.exe` | `toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe` | `03d0f3c928e4ed49354036af914fef3f7a9e33de696352b102641ca1ead889d6` |
  | `llvm/bin/libwinpthread-1.dll` | `toolchains/llvm/prebuilt/windows-x86_64/bin/libwinpthread-1.dll` | `85f078150d0c1deef7182b27434c4f3e53314512eb21c77cce2fc72df325b270` |
  | `llvm/lib64/clang/5.0.300080/include/*` (107 headers) | `toolchains/llvm/prebuilt/windows-x86_64/lib64/clang/5.0.300080/include/*` | `llvm.sha256` |
  | `libgcc.a` | `toolchains/arm-linux-androideabi-4.9/prebuilt/windows-x86_64/lib/gcc/arm-linux-androideabi/4.9.x/armv7-a/libgcc.a` | `749c8afaa67b31a307b52d54ca1f16e1d156163a663c4c96cfdcbc685a7b03e2` |

  `llvm.sha256` lists every file under `llvm/` (check: `cd llvm && sha256sum -c ../llvm.sha256`).
- **Our changes:** none.
- **Licence:** the NDK's: LLVM/Clang under the University of Illinois/NCSA licence, `libgcc.a` under the GPL with the
  GCC Runtime Library Exception, `libwinpthread-1.dll` (MinGW-w64 winpthreads) under its MIT-style licence; the NDK
  zip is distributed under the Android SDK licence terms. The NDK's `NOTICE` files aren't vendored.

`tools/vendor-thirdparty.sh --ndk` downloads them again and diffs them; without `--ndk` it checks the sha256s.
