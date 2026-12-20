# 2026-10-31: the compiler's source, pinned

## Done

- Found the exact sources of the original compiler: NDK r15c's `toolchains/llvm/prebuilt/*/repo.prop` (Linux and
  Windows alike) pin `platform/external/llvm` at `40629e6d` and `platform/external/clang` at `d3aef9bb`. Recorded in
  `docs/toolchain.md#the-compilers-source`.

## Learned

- `5.0.300080` is upstream r300080 (April 2017), merged into Android's `dev` branch on 2017-04-27, plus a few Android
  merges up to 2017-05-31: GVN Hoist disabled, the PR33031 stack-offset fix, an ArgPromotion fix, build changes.
- Several mechanisms in `docs/symptoms/` were explained by reading LLVM "5.0" source (the 5.0 release is five months
  newer). They still describe what the binaries show, but any explanation that cites a specific pass, threshold or
  TableGen pattern should be checked against the pinned tree. **Unconfirmed** until someone does.

## Next

- An assertions-enabled build of these trees would allow `-debug-only=regalloc` / `isel` traces, which the NDK
  binaries can't produce: the main tool still missing for register-allocation and block-placement near-misses. A
  Linux build differs from `clang.exe` only where a host sort decides (`#the-windows-host`).
