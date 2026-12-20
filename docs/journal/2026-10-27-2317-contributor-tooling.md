# Tooling for more contributors

## Done

- The helper scripts agents kept rewriting in scratch directories (and losing on restarts) are tools now, on a
  shared library, `tools/armdis.py` (a function's items from the original via `tools/elfmodel.py`'s cache, or from
  one of our objects; literal pools from the mapping symbols):
  - `tools/anno.py`: a function's disassembly with GOT slots, PLT call targets, strings, `vldr`/`adr` constants
    (`-l`: source lines; `--obj`: ours, with relocations; `--words`/`--ptrs`: data).
  - `tools/idiff.py`: our function aligned with the original's instruction by instruction (PC-relative offsets and
    `bl`/`blx` ignored), only the differing regions printed, with a ratio.
  - `tools/switchcases.py`: a `tbb`/`tbh` switch split into cases, each with the blocks it reaches; shared tails once.
  - `tools/permuter.py --cases` (permute a switch's case groups) and `--exhaustive -j N` (every order, in parallel).
- `tools/wipcheck.py`: fails when a change costs a `wip/` draft it didn't touch matching functions. CI: `build.yml`
  uploads `build/wip-matching.csv` and `wip/` as `wip_matching`, `verify.yml` checks against main's last build
  (**unconfirmed**: written while Actions couldn't run).
- `tools/verify-pr.sh PR | --ref REF`: `verify.yml`'s checks locally, the compile in a bubblewrap sandbox
  (`docs/workflow.md#ci`); `bubblewrap` is in `devenv.nix`. `tools/ci-pr-files.sh` skips its shallow fetch when the
  commit is already there (a worktree of a full clone would otherwise make the shared repository shallow).
- The `decompile-unit` skill: pacing (stop drafting ~30 turns before the limit, keep the tree building, resume from
  `wip/`), FAKEMATCH discipline, enum names from the DWARF, scratch output outside the repository, the new tools, the
  regression check; contributors open the PR, the maintainer merges.

## Learned

- Tests: `idiff.py` aligns `ProcessCommands400To499` (script2, matching) 985/985 and shows `LoadFromFile`'s
  drift (wip TouchInterface); `switchcases.py` splits the same handler into its 34 targets; `permuter.py --cases
  --exhaustive` found a matching order of `emu_glEnable`'s 7 shuffled case groups in 2.5 minutes (5040 orders, 8 at a
  time), where the hill climb stalled at 35: for case order, use `--exhaustive`. `verify-pr.sh --ref origin/main`:
  compile, match, format ok in about 2 minutes with the base built.
- The NDK clang in the devenv shell is self-contained in `/nix/store` (interpreter and RUNPATH there), so the
  sandbox only needs `/nix/store`, the sources, `/bin/sh` and `/usr/bin/env`.
- In an object, a call is `bl` until the linker turns it into `blx` (ARM PLT entries): alignment must ignore that.
- bwrap applies mounts in order: `--tmpfs /tmp` has to come first, or it hides binds under `/tmp`.

## Decided

- Losses in a draft the change itself modified are a warning, not a failure: the author's trade-off, visible in the
  review. Losses in untouched drafts fail.
- The baseline is main's build, not a committed file (parallel pull requests would conflict on it).

## Next

- Check the `verify.yml` wip step on the first pull request once Actions runs again.
- Fold `docs/symptoms/` into `docs/decompiling.md`'s table; a claim policy for stale claims (separate pass).
