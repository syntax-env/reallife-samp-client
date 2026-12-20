# 2026-10-30: locals.py follows abstract origins, casediff.py, lines.py --cols

A tooling session (no chunk): three gaps the day's decompiling sessions kept working around.

## Done

- **`tools/locals.py`** now parses the function's whole compile unit (`llvm-dwarfdump --debug-info=CU -c`, about
  0.1 s) and follows `DW_AT_abstract_origin`/`DW_AT_specification`. A function that was also inlined somewhere
  (`CTrain::FindClosestTrackNode`) keeps its locals' names, types and declaration lines only on its abstract DIE, and
  the concrete copy lists only the variables that got a location. The abstract tree is now the skeleton, so locals
  the concrete copy leaves out are printed too, marked `[abstract only]`. Concrete lexical blocks are matched to
  abstract ones through their variables' origins, and inlined calls are listed with their call line, code ranges
  and their own parameters and locals. Locals are sorted by declaration line, and `#N` gives each one's position in
  the DWARF's listing (the order of first DBG_VALUE). `--dwarf-order` keeps the listing order instead.
  `DW_AT_const_value`s print as `= const V`.
- **`tools/casediff.py`** (from the script9 session's scratch script): splits both copies' jump tables with
  `switchcases.py`'s decoding (now `switches(items, read)` plus a shared `cases()`) and compares each case's own
  blocks with `idiff.py`'s key. The blocks reached from `--shared` targets are compared as one pseudo-case.
  `-v CASE` aligns one case. On `ProcessCommands800To899` (`wip/Code/Control/script4.cpp`) it reports exactly the
  one case the draft's comment names (886). On the matching `ProcessCommands100To199` it reports none.
- **`tools/lines.py --cols`**: reads the compile unit's line table (`--debug-line=OFFSET` for the original; for an
  object, the sequence whose `DW_LNE_set_address` is relocated against the function's section) and groups the
  instructions by `file:line:column`. This replaces calling `llvm-dwarfdump --lookup` once per address.
- Fixes found on the way: `armdis.Object` dropped the encoded target of relocated calls and branches, which pointed
  back into the function (a stray block leader in `switchcases.cases`). `idiff.key` didn't treat a conditional
  call (`bleq` against the original's `blxeq`) as a call, so `idiff.py` reported a difference in a matching
  function.
- `docs/decompiling.md` §4.11: the column rules found by today's sessions, briefly, and locals.py's new output.

## Learned

- In clang 5's DWARF, a concrete lexical block has no `DW_AT_abstract_origin`, and a block without variables is
  folded into its parent. Concrete blocks can only be matched to abstract ones through their variables' origins,
  and a concrete block can stand for an abstract block nested a level deeper (`RpAnimBlendNodeUpdateKeyframes`'s
  `pAssoc` and `i` blocks).

## Next

- `tools/locals.py` still says "(no DWARF)" when `--lookup` finds no subprogram for the address. A fallback through
  `--name` wasn't needed for today's examples.
