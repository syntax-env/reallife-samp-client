# Progress tracking

Progress is published on [decompilati.onl](https://decompilati.onl). This document describes what we measure and
how it gets reported.

**Status:** the report generator (`tools/report.py`, `make report`) and the CI workflow
(`.github/workflows/ci.yml`) run on GitHub's `ubuntu-24.04` runners, from the repository alone (no APK since
2026-11-30). The workflow installs Nix (`cachix/install-nix-action`) and uses `nix-shell` for build tools. Live:
the project is [grand-theft-auto-san-andreas-android-v2-10](https://decompilati.onl/projects/grand-theft-auto-san-andreas-android-v2-10), fed by the GitHub App from `main`'s runs; its badges are at the top of the
[README](../README.md) (`https://decompilati.onl/badge/grand-theft-auto-san-andreas-android-v2-10.svg`, and `/matching.svg`, `/functions.svg`, `/linked.svg`).

There are two versions: **`armv7`**, the primary target (`lib/armeabi-v7a/libGTASA.so`, `make report`, artifact
`armv7_report`), and **`arm64`** (`lib/arm64-v8a/libGTASA.so`, `make report-arm64`, artifact `arm64_report`); both
reports take the identical build (`build/libGTASA.so`, `build/arm64/libGTASA.so`) as the original, the
same game code for AArch64: the units the arm64 build links from source count whole, the others per function
([below](#arm64)).

## What we measure

Primary target: `lib/armeabi-v7a/libGTASA.so`. Measured in **bytes of code**, using each function's symbol size.

| Field | Meaning for this project |
|---|---|
| `code.total` | Size of all functions we decompile. Baseline: **3,979,688 bytes** in 15,682 functions (see [binaries.md](binaries.md#code-size-armv7)); the first figure, 3,987,406 bytes in 15,721, wrongly counted 39 NDK library functions |
| `code.matching` | Size of functions whose compiled code is identical to the original |
| `code.non_matching` | Size of functions that are decompiled and functionally equivalent, but don't match yet |
| `code.linked` | Size of compile units that are fully matching and linked from our source alone |
| `functions.total` / `functions.matching` | Function counts |
| `data.total` / `data.done` | `.rodata`, `.data`, `.data.rel.ro` owned by decompiled units |

Third-party libraries we can build from upstream source (OpenAL Soft 1.15.1, libpng 1.6.34, zlib 1.1.3,
mpg123 1.13.3, libjpeg 6b and part of the NVIDIA samples code: 1,477 functions, 491,788 bytes) are **excluded** from
every figure. See [third-party.md](third-party.md). They still have to match for a matching `libGTASA.so`, but that's
tracked in that document, not on decompilati.onl. Third-party code with no available source is counted.

## Areas

decompilati.onl draws a map of areas (up to 4 levels deep). Ours will mirror the original source tree from the DWARF
compile units, so each tile corresponds to a real directory or file:

```
Game                 C:/Projects/GTASANew/Code/...   3,561,674 bytes
├── Control
├── Core
├── Task
├── FrontEnd
├── Vehicles         Automobile.cpp, Bike.cpp, Heli.cpp, ...
├── ...
RenderWare (RWMBR)   ../../RWMBR/SDK/...                355,236 bytes
├── driver
├── rq
├── gl2toes2
├── ...
Platform                                                 70,496 bytes
├── OSWrapper        War Drum OS wrapper                 50,002 bytes
├── NVIDIA           nv_event, nv_syscaps, nv_util,      19,786 bytes
│                    nv_file, nv_apk_file
└── OpenAL           alConfigMob.c                          708 bytes
```

RenderWare is third-party code too, but has no available source, so it's decompiled and counted as its own area.

Each function is assigned to an area through the compile unit that contains its address (`DW_AT_low_pc` /
`DW_AT_ranges`). Mixed compile units (`OSWrapperInt.cpp`, `OpenALSoftInt.c`) are split by the source file each
function is declared in, and sourceable third-party files are excluded.

## Reporting

`tools/report.py` writes the report in **objdiff's report format** by default, because that's the only format
decompilati.onl's GitHub App reads from an artifact (`src/github_app.rs` in its source parses `objdiff::Report`). It
has one category per top-level area (Game, RenderWare, Platform) and one unit per file, named by its path in the area
(`Renderer/birds.cpp`). The site turns that into two levels of areas. `--format native` writes decompilati.onl's own
format instead, with the full three-level tree, for the API. What it counts:

- **Functions:** every function symbol of the original by its size, one per address. Each is assigned to the
  original object whose code ranges hold it (`config/units.csv`), and through it to an area.
- **The two unity builds:** `OSWrapperInt.cpp` and `OpenALSoftInt.c` are split by the file the DWARF says each
  function was defined in. The DWARF pass takes ~15 s.
- **Matching:** a function is `matching` when its unit builds from `src/` (or, for `OpenALSoftInt.c`, from
  `thirdparty/` through `config/thirdparty.csv`: its wrapper includes the decompiled `alConfigMob.c` from `src/`) and
  it isn't listed in `config/nonmatching.csv`. The listed ones are `non_matching`: decompiled, same size, taken from the original.
  This is only true after `make` reported the library identical, so `make report` depends on the compare.
- **Drafts in `wip/`** (until 2026-11-30, when the build stopped compiling them: there are none left) counted their
  matching functions (`tools/report.py --wip-matching`, still accepted).
- **Linked:** `code.linked` counts the units built entirely from `src/`, with nothing taken from the original.
- **Not counted yet:** `data`.

In the native format the areas go Game by directory, then file; RenderWare by SDK directory, then file; Platform as
OSWrapper, NVIDIA and OpenAL. That's three levels and ~635 areas, within the site's limits (4 levels, 2000 areas). In
objdiff's format, `non_matching` travels as `fuzzy_match_percent` (matched plus non-matching bytes over the total),
which the site turns back into bytes exactly.

**Sending it: the GitHub App, no API key** (user decision). decompilati.onl's GitHub App imports every
`<version>_report` artifact of each successful workflow run on the default branch, at the run's commit.
`.github/workflows/ci.yml` does this on pushes to `main`, in its two jobs, side by side, with no game files and no
secrets (since 2026-11-30; [workflow.md](workflow.md#ci)):

1. `armv7` runs `make report` in `nix/ci-shell.nix` (devenv's tools without Ghidra and the like, on devenv's pinned
   nixpkgs): the build from the repository alone, the hash check, then the report with the built library as the
   reference (it is the original once the check passed), and uploads `build/report.json` as `armv7_report`.
2. `arm64` runs `make ARCH=arm64`, then `make report-arm64`, and uploads `build/arm64/report.json` as
   `arm64_report` ([arm64](#arm64)). Both jobs must pass now (they're the pull requests' checks too): a failure in
   either costs the run, and so both reports, where `build.yml`'s arm64 job used to be `continue-on-error`.

The reports from the built library are byte-identical to the ones `tools/report.py` wrote against `lib/` (checked
2026-11-30 for both versions).

**Fallback, from a local tree:** use this if GitHub Actions is unavailable,
`tools/post-reports.sh` posts the reports through the API instead (`POST https://decompilati.onl/api/v1/progress`
with `Authorization: Bearer` and the key from `~/.config/gtadecomp-key`, never in the repository; user decision). It
takes `main`'s commits newer than the last successful `ci.yml` run, builds each with `make report` in a worktree
(`../gtasa-report`, with its own `build/`) and posts it as version `armv7` with the commit's hash, subject and date
(`timestamp`, so the history lines up). Then, best effort, it runs `make report-arm64` in the worktree and posts
`build/arm64/report.json` the same way as version `arm64`; a commit from before that target existed, or any failure
there, only skips arm64 (armv7's posting and the record of posted commits are as before). Posted commits are kept in `~/.config/gtadecomp-posted`; `-n` lists what it
would post. Run it after each merge until CI is back; the GitHub App then takes over again.

The reports are uploaded on pushes to `main` only; pull requests run the same jobs and upload nothing
([workflow.md](workflow.md#ci)). A run whose library differs fails before the report
step, so a broken `main` reports nothing. Past runs can be imported from the project dashboard ("Import history from
GitHub Actions") while GitHub keeps their artifacts (90 days).

Reference: [decompilati.onl docs](https://decompilati.onl/docs) ([report format](https://decompilati.onl/docs/report-format),
[objdiff & GitHub App](https://decompilati.onl/docs/objdiff)).

## arm64

The second version, `arm64`, reports the same units and areas from `lib/arm64-v8a/libGTASA.so`, with its own
functions and code sizes (baseline: 4,405,532 bytes in 15,644 functions, [binaries.md](binaries.md#code-size-arm64)).
`tools/report.py` switches to it when the binary is AArch64; `make report-arm64` writes `build/arm64/report.json`
(objdiff's format; `--format native` works too).

- **Functions to units:** `config/units.csv`'s code ranges are armv7's, so each arm64 function goes to the unit whose
  source is the arm64 DWARF compile unit holding it (both binaries have the same 715 compile units, one per source).
  The areas, the unity builds' split by defining file and the exclusions are armv7's.
- **Linked units count whole**, as on armv7: `make report-arm64` runs the arm64 build (`make ARCH=arm64`,
  [source-layout.md](source-layout.md#the-arm64-build)) and, when `build/arm64/libGTASA.so` is identical to the
  original, passes `--linked build/arm64/linked.txt`: the units linked from source (every unit with an arm64 object
  but `config/nonmatching-arm64.csv`'s). All their functions count as matching, and their code as `linked`
  (`complete_code`). When the build isn't identical, nothing counts as linked and every unit is counted per
  function (the report is still written). First run (2026-11-03, #1680): 288 units linked from source, 255,084 bytes
  linked; 14,266 of 15,644 functions and 3,229,428 of 4,405,532 bytes matching.
- **Elsewhere matching is per function**: a function is `matching` when its unit's arm64 object
  (`build/arm64/cc/<object>`, compiled by `GTASA_ARCH=arm64 tools/cc.sh`, #1677) has a function of one of its names
  whose bytes equal the original's but for what the linker fills in. That's `tools/funcdiff.py`'s comparison, which
  masks only the field each AArch64 relocation fills in (ADRP pages, the low 12 bits of an ADD or LDR, branch and BL
  targets, GOT slots), also masks a B or BL that leaves the function with no relocation (a call to a local function,
  resolved by the assembler, whose offset moves with the sizes of the functions in between; its target isn't
  checked), and puts back the 27 instructions ld moved into Cortex-A53 erratum veneers
  ([binaries.md](binaries.md#code-size-arm64)). A function its object has but with other bytes is `non_matching`,
  whatever its size: decompiled, not there yet (the site's partially matched). `config/nonmatching.csv` and the
  `wip/` drafts (armv7's) aren't used. With no arm64 objects, everything is unmatched, and the report is still written.
- **`make report-arm64` compiles first**: it runs `make -k compile ARCH=arm64` (every unit with a source, into
  `build/arm64/cc`; with all cores unless make already runs in parallel), then the arm64 build and compare, then the
  report. A unit that doesn't compile is only warned about, and its functions count as unmatched. It doesn't depend
  on armv7's compare. Its reference is `build/arm64/libGTASA.so` when that build is identical, else
  `lib/arm64-v8a/libGTASA.so` if it's there (nothing counts as linked then), else it fails. First
  run (2026-11-03, #1677): 14,265 of 15,644 functions and 3,229,420 of 4,405,532 bytes matching (Game 2,882,928 of
  3,891,856 bytes, RenderWare 282,416 of 429,784, Platform 64,076 of 83,892); a clean compile under wine takes about
  a minute on 24 cores.
- `tools/funcdiff.py lib/arm64-v8a/libGTASA.so --counts build/arm64/decompiled.txt` counts per compiled object
  instead (19,130 of 20,575): every function symbol of our objects, so third-party units (1,400 of 1,402 matching)
  and each object's own copy of an inline or template function count, where the report counts each of the
  original's functions once and leaves third-party code out.
- `tools/funcdiff.py lib/arm64-v8a/libGTASA.so build/arm64/cc/<object> [-v]` checks one arm64 object by hand (`-v`
  disassembles AArch64).

## Setup checklist

- [x] Write the report generator (`tools/report.py`, `make report`)
- [x] Add the CI workflow (`.github/workflows/build.yml`; `ci.yml` since 2026-11-30)
- [x] (Until 2026-11-30, when the build stopped needing it: the secrets can go.) Host the APK behind a password (`https://gtasa.alma.mu/gtasa-v2.10.apk`, nginx basic auth on alexis.loading.es)
  and set the `APK_URL`, `APK_USER` and `APK_PASSWORD` repository secrets. The first CI run built identical
- [x] Register the project on decompilati.onl (needs a cover image); the repository is private, so it's added by
  name once the GitHub App is installed on it
- [x] Install the GitHub App on the repository, set the project's artifact setting on the dashboard to
  `armv7_report` (or `*`; empty imports nothing), and check that a run on `main` gets imported
- [ ] arm64: set the project's artifact setting on the dashboard to `*` (or list both `armv7_report` and
  `arm64_report`) so the GitHub App imports the second version too, and check that a run on `main` shows both
  versions with armv7's history unchanged (a maintainer's dashboard change)
