# 2026-11-30: The build without the APK

**Done**

- `make` and `make ARCH=arm64` build byte-identical libraries with no game files (no APK, no `lib/`). What the build
  took from the original is under `orig/`, written by the new `tools/orig.py` (`docs/source-layout.md#the-build`):
  - `orig/<arch>/pieces.tar.zst`: the 715 pieces `tools/split.py` / `tools/split64.py` write, plus `late_commons.o`,
    with every section header kept and only the debug sections, `.comment`, `.ARM.attributes` (the probe's), symbol
    and string tables and group sections keeping contents. Code, data and unwind sections become `SHT_NOBITS` of
    the same size, relocation sections empty. `zstd -19`: 13,495,968 bytes for armv7 (85.7 MB of pieces, 78.9 MB
    left after stripping, almost all `.debug_str`, `.debug_info` and `.symtab`), 11,357,693 for arm64. `--long=27`
    only saved 3%. Packing twice gives the same bytes.
  - graft's one read of the piece's code or data (an unreferenced compiled string section is kept when the piece has
    the same bytes) uses SHA-256s now, from `<piece>.strings` in the archive.
  - The link's libraries are stubs: `orig/<arch>/<library>.txt` (0.19 to 0.35 MB of text each) lists the ELF
    header's fields, `DT_NEEDED`/`DT_SONAME`, the section headers, the version references, `.ARM.attributes` and
    every `.dynsym` entry in order; `tools/orig.py` writes a shared object from it (its own `.dynsym`, `.dynstr`,
    `.hash`, `.gnu.version`, `.gnu.version_r`, `.dynamic`, no code or data). libOpenAL32's `.bss` alignment is the
    lowered one `PATCHED_LIBS` gave.
  - `orig/originals.txt` holds both originals' SHA-256 and size; `tools/orig.py check` is `make`'s last step.
  - The NDK's objects were already the NDK's (crtbegin/crtend, `libandroid_support.a`, the committed Windows
    `libgcc.a`); the hash check is the proof they're the bytes the original linked.
- `make orig-data [ARCH=arm64]` rewrites `orig/` from `lib/` (split into `build/orig-split/<arch>`).
  `tools/arm64link.py` uses those full pieces now. `wip/` handling is gone from the build (`configure.py`, the
  Makefile's `wip-matching.csv`), and `tools/wipcheck.py`, `tools/verify-pr.sh`, `tools/ci-pr-files.*` and
  `tools/setup-nix-portable.sh` are removed.
- CI is one workflow, `ci.yml`: jobs `armv7` (format check, `make report`) and `arm64` (`make ARCH=arm64`, on `main`
  `make report-arm64`), on `pull_request` and pushes to `main`, no secrets, `contents: read`, no hand-posted
  statuses, no fork guard. Reports take the built library as the reference; they're byte-identical to the ones
  against `lib/` for both versions.
- Timings (24 cores, devenv): a clean clone with no `lib/`, `make` 1m03s and then `make ARCH=arm64` 35s; with `lib/`,
  48s and 38s. On GitHub's runners the pull request run took 4m49s (armv7, with the report) and 2m49s (arm64).

**Learned**

- A stub library can't make its sections `SHT_NOBITS`: ld.bfd takes a shared library's data symbol in a section
  that isn't loaded for a common (`_bfd_elf_merge_symbol`'s `newdyncommon`), so the game's common `RTPrioLevel`
  won over libOpenAL's definition, where the original imports it (`.dynsym` and `.bss` differed). Keeping each
  allocated section's type, with its header pointing past the end of the file, is enough: ld never reads a
  library's contents.
- The original's `.dynsym` order doesn't need anything else from the libraries: same symbols, versions, sizes and
  section kinds give the identical file.
- A clean clone under the Claude Code scratch directory in `/tmp` failed to compile (`asm/types.h` not found through
  wine); the same clone under `build/` built fine: `clang.exe`'s `MAX_PATH` limit on input paths, as
  `docs/toolchain.md` says. Clone test trees to a short path.

**Decided**

- Only debug info, symbol tables, section headers, the stub symbol lists, `.ARM.attributes` of the libraries and
  hashes are committed (the maintainer approved the first three; the libraries' build attributes are a few dozen
  bytes of metadata ld merges into the output's, kept to be safe).

**Next**

- The maintainer: make `armv7` and `arm64` the required checks on `main` (in place of the three `verify / ...`
  statuses), and drop the `APK_*` secrets.
