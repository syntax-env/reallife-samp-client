---
name: decompile-unit
description: Decompile a chunk of GTA:SA Android units (or one unit) to byte-matching C++ in this repo — claim the GitHub chunk issue, write headers and source under src/, iterate with make diff / funcdiff / permuter until make reports libGTASA.so identical, mark workarounds FAKEMATCH, open the PR. Use when asked to work on a chunk issue, decompile a unit or function, or fix a non-matching function.
---

# Decompile a unit

Follow `docs/decompiling.md` (the playbook) and `docs/workflow.md` (claiming, branches, PRs). Read `CLAUDE.md`
first for the environment (NixOS: run everything through `direnv exec .`).

1. **Claim**: comment on the chunk issue (`gh issue comment N -R Almamu/gtasa-android-matching`), branch from `main`
   as `chunk-<N>-<name>`. Ask the user before creating new issues other than FAKEMATCH cleanup ones and the `Nonmatching:` issues
   `tools/nonmatching.py --create` opens. If a draft of
   the unit is already in `wip/`, start from it: its first comment says what's left.
2. **Know the unit**: its row in `config/units.csv`, its piece in `build/split/obj/` (run `make` once if missing),
   its functions in source order with `tools/defsites.py`, reference headers in `build/dwarf-headers`.
3. **Headers**: hand-write only what the unit needs under `src/` at the original paths; inline functions where the
   DWARF says they were defined. Check with `tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --check-src src`.
   Enum values: look the name up in the DWARF (`llvm-dwarfdump --name=X`) rather than writing a literal.
4. **Source**: one file per unit at `src/<source>` (or `wip/<source>` while it doesn't match), functions defined in
   the original's source order (layout depends on it). Then `make diff`, and `tools/funcdiff.py ... -v -f MANGLED`
   for one function. Read the original with `tools/anno.py` (calls, GOT slots, strings, constants; `-l` for source
   lines) and `tools/lines.py` (`--cols` for columns); draft a big `switch` handler from `tools/switchcases.py`
   and compare it case by case with `tools/casediff.py`.
5. **Iterate** with the symptom table in `docs/decompiling.md` §4 (and `docs/symptoms/`). `tools/idiff.py` aligns a
   large function instruction by instruction; `tools/permuter.py` searches statement order (`--cases` for case
   order, `--exhaustive` for every order). Never trust a result from a compile that failed: check funcdiff's
   `OK`/`XX` line, not just a count. `funcdiff` ignores relocated bytes, so only `make` catches a wrong call target.
   The DWARF lists a scope's locals out of declaration order, but each local's declaration line is right
   (`docs/decompiling.md` §4.11). When a function stays stuck after the §4 rows that fit (register allocation, a
   reload, a copy), work from the IR (`docs/decompiling.md` §5): reproduce the object from `-emit-llvm` IR
   (`tools/cc.sh --ir`), cut it to the function (`tools/irfunc.py`), find the IR edit that gives the original's
   bytes (phi order, branch weights, lifetime markers, instruction order), then the source that gives that IR.
6. **Workarounds**: anything that matches but contradicts the DWARF or the line table gets
   `// FAKEMATCH: <why>` and a `cleanup`-labelled issue: declaration lines, statement order, case order, an extra
   local, a cast, a type, duplicated code. Tag every one; it's easy to under-report them. Units that don't match go
   to `wip/` (with a first comment saying what's left); one or two stubborn same-size functions can go in
   `config/nonmatching.csv` (each object with rows gets a `nonmatching` issue, `tools/nonmatching.py --create`,
   once the pull request merges; say in your report that it's needed rather than opening it yourself). `wip/` drafts are compiled and their matching functions count toward progress, so a
   draft must compile.
7. **Pace yourself**: keep the tree buildable as you go (the draft compiles, `make` stays identical), save copies
   of working states, and stop drafting new functions about 30 turns before your turn limit, to leave room for the
   wrap-up. If you're cut off, the next session resumes from the `wip/` file. Keep all scratch output (permutation
   files, backups, listings) outside the repository.
8. **Done**: `make` prints `build/libGTASA.so: identical to the original`; `make ARCH=arm64` prints the same
   for `build/arm64/libGTASA.so`; header checks pass;
   `tools/format.sh` has formatted the files you changed (CI checks it); general findings in `docs/headers.md` (or
   the doc they belong to) and a new `docs/journal/` entry (named with `date -u +%Y-%m-%d-%H%M`, never a date you work out) (new symptoms in `docs/symptoms/`, one file each, with a `Family: 4.x` line naming §4's section);
   commit (with the attribution lines the session requires), push and open the PR referencing the issue ("Part of
   #N" while units remain in `wip/`, "Closes #N" when the chunk is done). Merging is the maintainer's job, once
   CI's two checks, `armv7` and `arm64`, pass (`docs/workflow.md#ci`).
9. **Park what you leave**: if the chunk isn't closed and you (or the session) won't continue it now, release it
   once the PR has merged: `tools/release.py N --note "<the snag, or what you'd try next>" --post` (preview without
   `--post`). It tells the next person where each unit stands, and frees the chunk at once (`docs/workflow.md#claims`).
