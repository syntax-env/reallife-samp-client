# 2026-10-21: docs laid out to avoid merge conflicts

**Done**

- The journal is now `docs/journal/`, one file per entry (the 85 entries of `journal.md` split in their written
  order as `0001-` to `0085-`; new ones are `YYYY-MM-DD-HHMM-<slug>.md`). See its README.
- New symptoms for `docs/decompiling.md`'s table go in `docs/symptoms/`, one file each, folded into the table from
  time to time.
- `CLAUDE.md` and `docs/roadmap.md` no longer keep a count or list of decompiled units, or the `wip/` list: `src/`,
  `wip/` (each file's first comment says what's left) and `make report` say it. `openglpipe.cpp` got its comment.

**Decided**

- The user wants the docs as conflict-free as possible for parallel contributions: no shared lines that every pull
  request edits. Progress goes in decompilati.onl's badges in `README.md` (waiting on the project's slug).

**Next**

- Add the badges once the project is registered on decompilati.onl.
