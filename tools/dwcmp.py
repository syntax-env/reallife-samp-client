#!/usr/bin/env python3
"""Compare the locals and inlined calls in our object's DWARF with the original's, function by function.

    python tools/dwcmp.py lib/armeabi-v7a/libGTASA.so our.o [-f MANGLED]... [-a] [-v] [--no-calls] [--frame]
        [--loclists] [--inlined] [--types] [--scopes]

Our objects are compiled with `-g`, so they carry the same kind of DWARF as the original: every function's locals
with their declaration lines and blocks. Where the two lists differ, the draft declares something the source
didn't (or the other way round), and that usually changes the code: a named temporary the original writes inline,
a dead local the draft gives a value, a local the draft lacks, or two declarations in another order. For each
function of `our.o` (or each `-f` name) this prints what differs:

- `missing:` locals the original has and ours doesn't (by name, every block of the function).
- `extra:` locals ours has and the original doesn't.
- `order:` the locals both have, in the original's order, when ours declares two of them the other way round (by
  declaration line, and for those on one line in one block by the DWARF's listing order, as `tools/locals.py`
  sorts them; locals on one line in different blocks, such as two expansions of one macro, aren't ordered).
- `inlined-missing:` locals of inlined callees (`callee.local`) the original has and ours doesn't: an inline body
  that declares a local ours doesn't, or a call ours doesn't inline. Only locals (`DW_TAG_variable`) are compared
  here: the callees' parameters follow from their signatures, and the same constructor or accessor
  (`CVector(x, y, z)`, `MagnitudeSqr`) shows up under another DIE in our objects.
- `fnscope-noloc:` function-scope variables the original lists before the parameters with no location (static
  locals, `docs/decompiling.md` §4.11) that ours lacks.
- `calls-missing:`, `calls-extra:`, `calls-moved:` the inlined calls (`DW_TAG_inlined_subroutine`: callee and call
  line) the original has and ours doesn't, the other way round, and those both have at another place, by callee
  with counts; a line below each says where (`--no-calls` leaves them out). An inline function (`CMaths::Max`)
  always leaves a record where its code survives, a macro (`MAX`) never does: an extra `CMaths::Min`/`Max`/`Abs`
  is usually a macro in the original. A missing helper (`CVector::MagnitudeSqr`, `CEntity::GetIsTypePed`) is
  one the original called where the draft spells its code out (an extra one the other way round). Each side's
  calls are put in source order (call line, then address) and aligned by callee, since our lines aren't the
  original's; a leftover pair to one callee is a match when it's at most 2 lines apart (by the line estimated
  from the matched calls around it: the scheduler can swap calls on one line), and `moved` otherwise. Calls
  inside matched inlined calls are compared the same way and printed with `in CALLER`: those are differences in
  a header's inline body, the same in every user (repeats in one function are printed once, with a count). An inlined
  call whose code all folded away leaves no record on either side, so its absence proves nothing.
- `--frame`: `frame-shift:N` when most stack locals (`DW_OP_breg13 SP+N` locations, inlined callees' included)
  sit N bytes from the original's (a frame larger or smaller by a spill slot or a local), and `frame:N` for the N
  locals that sit elsewhere after that shift, one line each with both offsets (`-` where a side keeps it in a
  register or doesn't have it). `-v` lists every stack local.
- `--loclists`: `loclists:NAMES` for the function's own parameters and locals (not its inlined calls') whose
  location has another shape than the original's, two lines each (`loc!`) with both shapes. A shape is the
  location list's entries in address order with runs of one kind folded: `=N` a constant (`DW_OP_constu N,
  DW_OP_stack_value`; a float's bits also as `(1.0f)`), `=+N`/`=-N` a signed one (`DW_OP_consts`, which LLVM
  emits only for a local whose type is a signed basic type itself: `int i`, where `Int32 i`, a typedef, gives
  `DW_OP_constu`), a register (`r4`, `d8`; `r1/r2` for a run over several),
  a stack slot (`sp+0x14`), `{...}` a composite of pieces (`_` for a piece with no location), `expr` anything
  computed, followed by the number of ranges in `[N]`; `const=N` is a `DW_AT_const_value` (one value over the
  whole scope) and `-` no location at all. The kinds are compared (constants by value, registers and slots by
  kind), not the ranges. These show statement shapes the list of locals can't: `=0 =1` against `const=0` is a
  flag that starts false and is set by `if (...) x = true;` where the draft assigns the condition (`x = a == b;`,
  `CProjectileInfo::Update`'s `bSuperMissiles`), `const=1` against `=1 =0` assignments the draft has and the
  original's DWARF doesn't, a leading `=0` only one side has an initialiser at the declaration (or a loop's first
  value written another way), `-` against a register a value only one side kept (an expression the other names,
  or writes again). Register against stack slot is register allocation, often a consequence of the rest. `-v`
  prints every local's shapes. Matching units show such differences too (the code can come out the same from another
  source), so read them as hints.
- `--inlined`: `inlined-loclists:CALLEE.NAMES` for the parameters and locals of inlined calls (nested ones too) whose
  location has another shape than in the original's copy of that call, compared as `--loclists` compares the
  function's own; one line per difference (`inl!`) with the callee (`Outer > Inner` for a nested one), the
  original's call lines (`@1290`; `@91>94` the outer and the inner call's), then both shapes. The same difference
  in several copies of one inline body is printed once, with every copy's call line (`operator-@2077,2142`). Each
  side's calls are paired by callee and the offset from the function's start first (where the code matches, two
  calls at one offset are the same call), then in source order as for `calls-*`. A parameter's `const=N` is the
  argument the call passed, even where its code folded away: a guessed `GetRandomNumberInRange(2, 5)` whose DWARF
  says `min const=3`, `max const=7`. A constant in `v1` on one side and `v2` on the other is a call's arguments
  the other way round (`CMaths::Min(1.0f, x)`, not `Min(x, 1.0f)`), `-` against a register a parameter only one
  side's copy kept (an argument passed as a temporary on one side and a named value on the other: `operator-`'s
  `v1` in `CWeapon::FireProjectile`), and a loop counter's constants where the inlined loop starts
  (`FindLeastFavoriteRadioStation`'s `i`, `=+2 =+1` against `=3 =2`: the loop starts at 1, not 2). Hints as well:
  a callee's `this` in a register on one side only is often register allocation.
- `--types`: the types of the parameters and locals both sides have (by name; of several with one name, those of
  one type are paired first), the function's own and those of its inlined calls (nested ones too, paired as
  `--inlined` pairs them), as the source spelled them: typedefs by name (`Int32`, `RwUInt8`), pointers,
  references, `const`/`volatile`, arrays with their bounds, function types, and structs, classes, unions and enums
  by their qualified name (compared by name: the two files' DIEs differ; an anonymous one is its kind and its
  members' or enumerators' names, `struct{x,y,z}`). `types:NAMES` lists the locals whose types differ once
  typedefs are resolved (another width, signedness, struct, pointer or reference: that changes code or logic,
  `MatFXGetData`'s `RwUInt8 pass` where the draft had `RwUInt32`), `consts:NAMES` those that differ only in
  `const` (`float` against `const float`: rarely code, but the source's spelling), `typedefs:NAMES` those that
  differ only in how a typedef spells one type (`int` against `Int32`, `int32` against `Int32`: the code is the
  same, but the original's spelling is the source's, and a constant of a plain `int` is `DW_OP_consts` where a
  typedef's is `DW_OP_constu`). One line each (`type!`) with the callee and its call lines for an inlined call's
  (`Outer > Inner@91>94`; the same difference in several copies is printed once), both types, and
  `(const only)` or `(typedef only)` for the last two kinds.
- `--scopes`: the lexical blocks (`DW_TAG_lexical_block`) the function's own locals are declared in, against the
  original's (inlined callees' blocks are their header's, the same in every user, and aren't compared). LLVM emits a
  block only for a scope that declares a local (one that only holds other scopes is flattened), so a local's depth
  counts the scopes around it that declare something. The original's blocks are paired with ours one to one: by
  the locals both declare in them (over all the locals either declares there) plus twice the share of code their
  ranges have in common (from each function's start; a block that shares no local needs 80% of its code in
  common), best pairs first. `scopes:NAMES` lists the locals declared somewhere else, `blocks-missing:N` and
  `blocks-extra:N` the blocks with no pair; a line below says how:
  `scope!` a local whose block isn't paired with the original's, with both sides' block paths (`depth N` then
  each block outermost first as `{LINE +lo..+hi}`: its first line, the first line-table row in its code from the
  function's own file (else the row at its start, `file:line`), and its first code range from the function's start,
  `+N` more ranges; ours are our lines); `nest!` the locals (each in a paired block) that a block on one side
  encloses and its pair on the other doesn't: a scope opened too early or too late, or a block nested in its
  sibling (`CCamera::CamControl`'s ped garage block inside the `GroundFound` one); `block missing`/`block extra`
  a block with no pair, with its locals. Blocks only one side has around a local (a draft's named temporary opens
  a scope where the original's declares nothing) change its depth without flagging it. Address-taken locals'
  scopes decide where clang puts their lifetime markers, so a scope differing around one changes the frame (stack
  colouring) or moves a reload. Locals the draft named differently can't pair their blocks by name (fix
  `missing:`/`extra:` first), and matching units show some differences (a register local declared in an outer
  scope changes no code), so these are hints too. `-v` prints every local's paths.

Names are compared, not lines (our lines aren't the original's), and types only with `--types`. A local the draft named differently
shows up as one missing and one extra: renaming it changes no code, but the DWARF's name is the source's. Functions
that agree print nothing (`-a` prints them as `OK`); `-v` adds both lists of locals with their lines. Functions with
no DWARF in the original (or not in our object) print `no DWARF`.
"""
import argparse
import bisect
import os
import re
import struct
import subprocess
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elfmodel  # noqa: E402
from locals import VARS, Dwarf, first_line, parse  # noqa: E402


class Local:
    def __init__(self, scope, kind, name, line, rank, block):
        # scope: () for the function's own locals (blocks included), (callee,) for an inlined callee's;
        # block: the DIE that lists it (locals on one line are only ordered within one block)
        self.scope, self.kind, self.name, self.line, self.rank, self.block = scope, kind, name, line, rank, block


def collect(d, die):
    """The function's parameters and locals and those of its inlined calls, each once, following abstract
    origins (a concrete DIE only lists the variables that got a location)."""
    out, seen = [], set()

    def line(v):
        s = first_line(d.attr(v, "decl_line"))
        return int(s) if s.isdigit() else 0

    def walk(node, scope):
        if node is None:
            return
        rank = 0
        for c in node.children:
            if c.tag in VARS:
                o = c.ref("abstract_origin")
                key = o if o is not None else c.off
                if c.tag == "variable":
                    rank += 1
                if key in seen:
                    continue
                seen.add(key)
                parent = d.get(o).parent if o is not None and d.get(o) is not None else node
                out.append(Local(scope, c.tag, d.name(c), line(c), rank, parent.off))
            elif c.tag == "lexical_block":
                walk(c, scope)
                walk(d.origin(c), scope)
            elif c.tag == "inlined_subroutine":
                sub = scope + (d.name(c),)
                walk(c, sub)
                walk(d.origin(c), sub)

    walk(die, ())
    walk(d.origin(die), ())
    return out


def own_locals(vs):
    """The function's own locals (not parameters, not its inlined calls'), in declaration order."""
    return sorted((v for v in vs if not v.scope and v.kind == "variable"), key=lambda v: (v.line, v.rank))


def before(x, y):
    """Whether x is declared before y: by line, and on one line by the listing order within one block (locals
    from one macro expansion on one line in different blocks aren't ordered)."""
    if x.line != y.line:
        return x.line < y.line
    return x.block == y.block and x.rank < y.rank


def reordered(ours, orig):
    """Whether two locals both lists have (by unique name) are declared the other way round in ours."""
    names = [v.name for v in ours]
    o = {v.name: v for v in orig if [w.name for w in orig].count(v.name) == 1}
    u = {v.name: v for v in ours if names.count(v.name) == 1 and v.name in o}
    common = list(u)
    return any(before(u[x], u[y]) and before(o[y], o[x]) for x in common for y in common)


def inlined_locals(vs):
    return {(v.scope[-1], v.name) for v in vs if v.scope and v.kind == "variable"}


def fnscope_noloc(d, die):
    """Variables listed before the parameters with no location: function-scope statics."""
    names = []
    for node in (die, d.origin(die)):
        if node is None:
            continue
        for c in node.children:
            if c.tag == "formal_parameter":
                break
            if c.tag == "variable" and "location" not in c.attrs and "const_value" not in c.attrs:
                names.append(d.name(c))
    return names


def compare(orig, odie, ours, udie):
    a, b = collect(ours, udie), collect(orig, odie)
    ua, ub = [v.name for v in own_locals(a)], [v.name for v in own_locals(b)]
    notes = []
    missing = [n for n in ub if n not in ua]
    extra = [n for n in ua if n not in ub]
    if missing:
        notes.append("missing:" + ",".join(missing))
    if extra:
        notes.append("extra:" + ",".join(extra))
    if reordered(own_locals(a), own_locals(b)):
        notes.append("order:" + ",".join(n for n in ub if n in ua))
    im = sorted(inlined_locals(b) - inlined_locals(a))
    if im:
        notes.append("inlined-missing:" + ",".join(f"{f}.{v}" for f, v in im))
    statics = {v.name for v in a if not v.scope and v.kind == "variable"}
    st = [n for n in fnscope_noloc(orig, odie) if n not in statics]
    if st:
        notes.append("fnscope-noloc:" + ",".join(st))
    return notes, own_locals(a), own_locals(b)


class Call:
    """One inlined call: the callee, its call line, its first address (to order calls on one line) and its DIE."""

    def __init__(self, d, die):
        self.name, self.die = d.name(die), die
        s = first_line(die.attrs.get("call_line"))
        self.line = int(s) if s.isdigit() else 0
        r = re.findall(r"\[(0x[0-9a-f]+), 0x[0-9a-f]+\)", die.attrs.get("ranges", ""))
        lo = first_line(die.attrs.get("low_pc"))
        self.low = min(int(a, 16) for a in r) if r else int(lo, 16) if lo else 0


def calls(d, node):
    """The inlined calls directly in a scope (through its blocks, not inside other inlined calls), in source order:
    by call line, then by address."""
    out = []

    def walk(n):
        for c in n.children:
            if c.tag == "lexical_block":
                walk(c)
            elif c.tag == "inlined_subroutine":
                out.append(Call(d, c))

    walk(node)
    return sorted(out, key=lambda c: (c.line, c.low))


def near(pairs, k, call, side):
    """The other side's line for call `k` of one side (`side` 0: the original's, 1: ours) that only that side
    has: the line of the closest matched call before it (after it, at the top), shifted by the same distance.
    None without matched calls."""
    if not pairs:
        return None
    before = [p for p in pairs if p[side][0] < k]
    p = before[-1] if before else pairs[0]
    return p[1 - side][1].line + call.line - p[side][1].line


def lcs(x, y):
    """The index pairs of a longest common subsequence of x and y. Not difflib's longest blocks first: a run of
    repeated calls (`CHID::CHID`'s 109 `Add(MappingPair(...))`) with two of them swapped would be aligned off by one."""
    lo = 0
    while lo < min(len(x), len(y)) and x[lo] == y[lo]:
        lo += 1
    hx, hy = len(x), len(y)
    while hx > lo and hy > lo and x[hx - 1] == y[hy - 1]:
        hx, hy = hx - 1, hy - 1
    n, m = hx - lo, hy - lo
    t = [[0] * (m + 1) for _ in range(n + 1)]  # t[i][j]: the LCS of x[lo+i:hx] and y[lo+j:hy]
    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            t[i][j] = t[i + 1][j + 1] + 1 if x[lo + i] == y[lo + j] else max(t[i + 1][j], t[i][j + 1])
    out, i, j = [(k, k) for k in range(lo)], 0, 0
    while i < n and j < m:
        if x[lo + i] == y[lo + j]:
            out.append((lo + i, lo + j))
            i, j = i + 1, j + 1
        elif t[i + 1][j] >= t[i][j + 1]:
            i += 1
        else:
            j += 1
    return out + [(hx + k, hy + k) for k in range(len(x) - hx)]


def compare_calls(orig, onode, ours, unode, path=()):
    """The inlined calls the original has and ours doesn't (`missing`), the other way round (`extra`), and those
    both have somewhere else (`moved`). Each side's calls are taken in source order and aligned by callee (a
    longest common subsequence): our
    lines aren't the original's, but the order is the same. Calls on one line are ordered by address, which the
    scheduler can swap, so a call left over on each side, to one callee and at most 2 lines apart (by the
    estimate), is a match too; a pair further apart is `moved`. The calls inside each pair are compared the same
    way. Returns (kind, path, callee, the original's line, ours, the other side's line estimated from the matched
    calls around a call only one side has), with None for what doesn't apply."""
    a, b = calls(orig, onode), calls(ours, unode)
    pairs = [((i, a[i]), (j, b[j])) for i, j in lcs([c.name for c in a], [c.name for c in b])]
    mi, mj = {p[0][0] for p in pairs}, {p[1][0] for p in pairs}
    miss = {i: near(pairs, i, a[i], 0) for i in range(len(a)) if i not in mi}
    extra = {j: near(pairs, j, b[j], 1) for j in range(len(b)) if j not in mj}
    out, close = [], []
    for limit in (2, None):  # the close pairs first, then the moved ones
        for i, est in list(miss.items()):
            js = [j for j in extra if b[j].name == a[i].name]
            j = min(js, key=lambda j: abs(b[j].line - est) if est is not None else 0, default=None)
            if j is None or limit is not None and (est is None or abs(b[j].line - est) > limit):
                continue
            if limit is None:
                out.append(("moved", path, a[i].name, a[i].line, b[j].line, est))
            del miss[i], extra[j]
            close.append(((i, a[i]), (j, b[j])))
    out += [("missing", path, a[i].name, a[i].line, None, est) for i, est in miss.items()]
    out += [("extra", path, b[j].name, None, b[j].line, est) for j, est in extra.items()]
    out.sort(key=lambda r: r[3] if r[3] is not None else r[5] if r[5] is not None else 0)
    for (_, x), (_, y) in pairs + close:
        out += compare_calls(orig, x.die, ours, y.die, path + (x.name,))
    return out


def pair_calls(orig, onode, ours, unode, bases, chain=()):
    """Every inlined call both sides have, nested ones too, as (chain, the original's DIE, ours), the chain being
    the (callee, the original's call line) of each call from the outermost one down. Calls to one callee at the
    same offset from each function's start (`bases`: the original's start, ours) are paired first: where the code
    matches, that's the same call whatever the lines say (two calls to one helper in other branches, whose order
    by line differs). The rest are paired by callee in source order, as `compare_calls` does, then any left over
    to one callee in order."""
    a, b = calls(orig, onode), calls(ours, unode)
    at = {(c.name, c.low - bases[0]): i for i, c in enumerate(a)}
    pairs = [(at[(c.name, c.low - bases[1])], j) for j, c in enumerate(b) if (c.name, c.low - bases[1]) in at]
    if len({i for i, _ in pairs}) != len(pairs):
        pairs = []  # two calls at one offset: leave it to the order
    ra = [i for i in range(len(a)) if i not in {i for i, _ in pairs}]
    rb = [j for j in range(len(b)) if j not in {j for _, j in pairs}]
    for i, j in lcs([a[i].name for i in ra], [b[j].name for j in rb]):
        pairs.append((ra[i], rb[j]))
    ra = [i for i in ra if i not in {i for i, _ in pairs}]
    rb = [j for j in rb if j not in {j for _, j in pairs}]
    for i in ra:
        j = next((j for j in rb if b[j].name == a[i].name), None)
        if j is not None:
            rb.remove(j)
            pairs.append((i, j))
    out = []
    for i, j in sorted(pairs):
        sub = chain + ((a[i].name, a[i].line),)
        out.append((sub, a[i].die, b[j].die))
        out += pair_calls(orig, a[i].die, ours, b[j].die, bases, sub)
    return out


def frame(d, die):
    """Each parameter's and local's stack offsets (`DW_OP_breg13 SP+N` in its location), by (scope, name), with
    or without any (an empty set: kept in registers or optimised out); the scope is the chain of inlined calls
    it's in."""
    out = {}

    def walk(node, scope):
        for c in node.children:
            if c.tag in VARS:
                offs = {int(x) for x in re.findall(r"DW_OP_breg13 SP([+-]\d+)", c.attrs.get("location", ""))}
                out.setdefault((scope, d.name(c)), set()).update(offs)
            elif c.tag == "lexical_block":
                walk(c, scope)
            elif c.tag == "inlined_subroutine":
                walk(c, scope + (d.name(c),))

    walk(die, ())
    return out


def compare_frame(orig, odie, ours, udie):
    """Every stack local of either side as (scope, name, the original's offsets, ours, whether both sides have
    it), by the original's offset, and the distance most locals both keep at one offset have moved by (ours minus
    the original's)."""
    a, b = frame(orig, odie), frame(ours, udie)
    rows = [(k[0], k[1], a.get(k, set()), b.get(k, set()), k in a and k in b) for k in set(a) | set(b)
            if a.get(k) or b.get(k)]
    rows.sort(key=lambda r: (min(r[2] or r[3]), not r[2], r[1]))
    shifts = Counter(min(r[3]) - min(r[2]) for r in rows if len(r[2]) == len(r[3]) == 1)
    return rows, shifts.most_common(1)[0][0] if shifts else 0


LOCENTRY = re.compile(r"^\[(0x[0-9a-f]+), (0x[0-9a-f]+)\): (.*)$")
PIECE = re.compile(r",?\s*DW_OP_(?:bit_)?piece 0x[0-9a-f]+(?: 0x[0-9a-f]+)?\s*,?\s*")


def loc_piece(expr):
    """One piece of a location expression as (kind, what it shows): `=N` for a constant (`DW_OP_constu N,
    DW_OP_stack_value`), `=+N`/`=-N` for a signed one (`DW_OP_consts`: LLVM emits those only for a local whose
    type is a signed basic type itself, `int` and not a typedef of it such as `Int32`), `reg` for a register (r5, d8), `sp` for a stack slot (sp+24), `addr` for a static,
    `expr` for anything computed (`r4+0x30`: an address into an object), `_` for a piece with no location."""
    e = expr.strip().strip(",").strip()
    if not e:
        return "_", "_"
    m = re.fullmatch(r"DW_OP_(?:const[0-9]?[su]|lit)\s*([+-]?(?:0x[0-9a-f]+|\d+))?(?:, DW_OP_stack_value)?", e)
    if m and "stack_value" in e:
        v = int(m.group(1), 0) if m.group(1) else int(re.search(r"lit(\d+)", e).group(1))
        if e.startswith("DW_OP_consts"):  # a local whose type is a signed basic type itself, not a typedef
            return f"={v:+d}", f"={v:+d}"
        s = f"={v}" if -0x10000 < v < 0x10000 else f"={v:#x}"
        if 0x10000 <= v <= 0xFFFFFFFF:  # a float's bits, most likely
            return s, f"{s}({struct.unpack('<f', struct.pack('<I', v))[0]:.7g}f)"
        return s, s
    m = re.fullmatch(r"DW_OP_reg(?:x|\d+) (\w+)", e)
    if m:
        return "reg", m.group(1).lower()
    m = re.fullmatch(r"DW_OP_breg13 SP([+-]\d+)", e)
    if m:
        n = int(m.group(1))
        return "sp", f"sp{'+' if n >= 0 else '-'}{abs(n):#x}"
    if e.startswith("DW_OP_addr"):
        return "addr", "addr"
    short = re.sub(r"DW_OP_(?:b?reg\w* )?", "", e).replace("plus_uconst ", "+").replace(", ", "").lower()
    return "expr", short


def loc_shape(attrs):
    """A variable's location as ([kinds], [what each shows], number of ranges): a location list's entries in
    address order (empty ranges left out), each a piece or `{piece,piece}` for a composite, with runs of one
    kind folded into one. A `DW_AT_const_value` is `const=N` (constant over the whole scope), a single expression
    one entry with no ranges (None), no location `-`."""
    if "const_value" in attrs:
        v = first_line(attrs["const_value"])
        return [f"const={v}"], [f"const={v}"], None
    loc = attrs.get("location")
    if loc is None:
        return ["-"], ["-"], None
    loc = loc.strip()
    if loc.endswith(")") and loc.count(")") > loc.count("("):
        loc = loc[:-1]
    entries, ranges = [], 0
    lines = loc.split("\n")
    if re.match(r"^0x[0-9a-f]+:", lines[0]):
        for l in lines[1:]:
            m = LOCENTRY.match(l.strip())
            if m and m.group(1) != m.group(2):
                entries.append(m.group(3))
                ranges += 1
    else:
        entries, ranges = [loc], None
    kinds, shows = [], []
    for e in entries:
        parts = [loc_piece(p) for p in PIECE.split(e)] if "piece" in e else [loc_piece(e)]
        if "piece" in e and parts and parts[-1][0] == "_":
            parts = parts[:-1]  # the split leaves an empty tail after the last DW_OP_piece
        k = parts[0][0] if len(parts) == 1 else "{" + ",".join(p[0] for p in parts) + "}"
        s = parts[0][1] if len(parts) == 1 else "{" + ",".join(p[1] for p in parts) + "}"
        if not kinds or kinds[-1] != k:
            kinds.append(k)
            shows.append(s)
        elif shows[-1].split("/")[-1] != s:  # one kind, another register or slot: show both
            shows[-1] += "/" + s
    return kinds or ["-"], shows or ["-"], ranges


def loclists(d, die):
    """The function's own parameters and locals (in its blocks, not its inlined calls') as (name, declaration
    line, kinds, shows, ranges), in declaration order. A local only the abstract DIE lists has no location (`-`)."""
    out, seen = [], set()

    def walk(node):
        if node is None:
            return
        rank = 0
        for c in node.children:
            if c.tag in VARS:
                o = c.ref("abstract_origin")
                key = o if o is not None else c.off
                rank += 1
                if key in seen:
                    continue
                seen.add(key)
                s = first_line(d.attr(c, "decl_line"))
                out.append((d.name(c), int(s) if s.isdigit() else 0, rank, c.tag) + loc_shape(c.attrs))
            elif c.tag == "lexical_block":
                walk(c)
                walk(d.origin(c))

    walk(die)
    walk(d.origin(die))
    out.sort(key=lambda v: (v[3] != "formal_parameter", v[1], v[2]))
    return [(n, line, k, s, r) for n, line, _, _, k, s, r in out]


def compare_loclists(orig, odie, ours, udie):
    """Each parameter and local of either side as (name, the original's (line, kinds, shows, ranges) or None,
    ours, whether both have it and the kinds differ), in the original's order; locals of one name are paired in
    order. One only one side has is `missing:`/`extra:` already."""
    a, b = loclists(orig, odie), loclists(ours, udie)
    rows, used = [], set()
    for name, line, k, s, r in a:
        j = next((j for j, v in enumerate(b) if v[0] == name and j not in used), None)
        if j is None:
            rows.append((name, (line, k, s, r), None, False))
            continue
        used.add(j)
        rows.append((name, (line, k, s, r), b[j][1:], k != b[j][2]))
    rows += [(v[0], None, v[1:], False) for j, v in enumerate(b) if j not in used]
    return rows


def compare_inlined_loclists(orig, ours, paired):
    """The parameters and locals of each pair of inlined calls (from `pair_calls`) whose location lists have
    another shape on the two sides, compared as `compare_loclists` does for the function's own: (chain, name,
    the original's (line, kinds, shows, ranges), ours), in the original's call order. A parameter neither side's
    inlined copy kept a location for is `-` on both, from the callee's abstract DIE."""
    out = []
    for chain, x, y in paired:
        out += [(chain, name, o, u) for name, o, u, differs in compare_loclists(orig, x, ours, y) if differs]
    return out


def inlined_loc_groups(rows, dm):
    """The differences of `compare_inlined_loclists` grouped by callee chain, name and both shapes (the same
    difference in every copy of an inline body is one), in order of first appearance: (label, name, the call
    lines of each copy, the original's shapes, ours)."""
    groups = {}
    for chain, name, o, u in rows:
        key = (tuple(c[0] for c in chain), name, tuple(o[2]), tuple(u[2]))
        groups.setdefault(key, []).append(">".join(str(c[1]) for c in chain))
    return [(" > ".join(dm[c] for c in k[0]), k[1], lines, " ".join(k[2]), " ".join(k[3]))
            for k, lines in groups.items()]


QUALS = {"const_type": "const", "volatile_type": "volatile", "restrict_type": "restrict"}
SCOPES = ("namespace", "class_type", "structure_type", "union_type", "enumeration_type")
ANON = {"class_type": "class", "structure_type": "struct", "union_type": "union", "enumeration_type": "enum"}


def type_text(d, off, strip=0, depth=0):
    """The type at DIE offset `off` as text: typedefs by their name (`Int32` and `int` differ: the source's
    spelling), or with `strip` 1 by what they name (to tell a spelling from another type), with 2 also without
    `const` (to tell a qualifier from another type); pointers, references,
    `const`/`volatile`, arrays with their bounds and function types spelled out; structs, classes, unions and enums
    by their qualified name (namespaces and enclosing classes). An anonymous one is its kind with its members'
    (enumerators') names, `struct{x,y,z}`: the DIEs of the two files differ, so types are compared by this text."""
    t = d.get(off)
    if t is None:
        return "void"
    if depth > 20:
        return "..."

    def inner():
        return type_text(d, t.ref("type"), strip, depth + 1) if t.ref("type") is not None else "void"

    if t.tag == "typedef":
        return inner() if strip else qualified(d, t)
    if t.tag in QUALS:
        x = inner()
        if strip >= 2 and t.tag == "const_type":
            return x
        return f"{x} {QUALS[t.tag]}" if x.endswith(("*", "&", ")")) else f"{QUALS[t.tag]} {x}"
    if t.tag == "pointer_type":
        return inner() + "*"
    if t.tag == "reference_type":
        return inner() + "&"
    if t.tag == "rvalue_reference_type":
        return inner() + "&&"
    if t.tag == "ptr_to_member_type":
        return f"{inner()} {type_text(d, t.ref('containing_type'), strip, depth + 1)}::*"
    if t.tag == "array_type":
        dims = ""
        for c in t.children:
            if c.tag == "subrange_type":
                n = first_line(c.attrs.get("count") or "")
                u = first_line(c.attrs.get("upper_bound") or "")
                dims += f"[{int(n, 0)}]" if n else f"[{int(u, 0) + 1}]" if u else "[]"
        return inner() + dims
    if t.tag == "subroutine_type":
        args = [type_text(d, c.ref("type"), strip, depth + 1) for c in t.children if c.tag == "formal_parameter"]
        args += ["..."] if any(c.tag == "unspecified_parameters" for c in t.children) else []
        return f"{inner()}({', '.join(args)})"
    if t.tag in ANON and not d.name(t):
        kids = [d.name(c) for c in t.children if c.tag in ("member", "enumerator") and d.name(c)]
        return f"{ANON[t.tag]}{{{','.join(kids)}}}"
    return qualified(d, t) or t.tag


def qualified(d, t):
    """A named type's name with its enclosing namespaces and classes (`CPools::Foo`); `DW_AT_name` only, as a
    linkage name would be mangled."""
    m = re.search(r'"(.*)"', t.attrs.get("name", ""))
    name = m.group(1) if m else ""
    p = t.parent
    while p is not None and p.tag in SCOPES:
        m = re.search(r'"(.*)"', p.attrs.get("name", ""))
        name = (m.group(1) if m else "(anonymous)") + "::" + name
        p = p.parent
    return name


def var_types(d, die):
    """The parameters and locals directly in a function or inlined call (in its blocks, not its inlined calls'),
    as (name, declaration line, (type, without typedefs, without typedefs and `const`)), parameters first, then in
    declaration order;
    the type from the variable or its abstract origin."""
    out, seen = [], set()

    def walk(node):
        if node is None:
            return
        rank = 0
        for c in node.children:
            if c.tag in VARS:
                o = c.ref("abstract_origin")
                key = o if o is not None else c.off
                rank += 1
                if key in seen:
                    continue
                seen.add(key)
                s = first_line(d.attr(c, "decl_line"))
                m = re.match(r"(0x[0-9a-f]+)", d.attr(c, "type") or "")
                off = int(m.group(1), 16) if m else None
                out.append((d.name(c), int(s) if s.isdigit() else 0, rank, c.tag,
                            tuple(type_text(d, off, strip) for strip in (0, 1, 2))))
            elif c.tag == "lexical_block":
                walk(c)
                walk(d.origin(c))

    walk(die)
    walk(d.origin(die))
    out.sort(key=lambda v: (v[3] != "formal_parameter", v[1], v[2]))
    return [(n, line, t) for n, line, _, _, t in out]


def compare_types(orig, odie, ours, udie, paired):
    """The parameters and locals both sides have (by name; of several with one name, those of one type first, then
    the rest in order) whose types differ, the
    function's own and those of each pair of inlined calls (from `pair_calls`): (chain, name, the original's
    type, ours, kind), the chain () for the function's own; the kind is `typedefs` when they differ only in how
    typedefs spell them, `consts` when only in `const` (and typedefs), `types` otherwise."""
    out = []
    for chain, x, y in [((), odie, udie)] + list(paired):
        a, b = var_types(orig, x), var_types(ours, y)
        pairs = {}
        for same in (True, False):  # locals of one name in several blocks: those of one type first
            for i, (name, _, t) in enumerate(a):
                j = next((j for j, v in enumerate(b) if v[0] == name and j not in pairs.values()
                          and (not same or v[2][0] == t[0])), None)
                if i not in pairs and j is not None:
                    pairs[i] = j
        for i, j in sorted(pairs.items()):
            name, t, u = a[i][0], a[i][2], b[j][2]
            if t[0] != u[0]:
                kind = "typedefs" if t[1] == u[1] else "consts" if t[2] == u[2] else "types"
                out.append((chain, name, t[0], u[0], kind))
    return out


def type_groups(rows, dm):
    """The differences of `compare_types` grouped by callee chain, name and both types (the same difference in
    every copy of an inline body is one), in order of first appearance: (label, name, the call lines of each copy
    (empty for the function's own), the original's type, ours, kind)."""
    groups = {}
    for chain, name, t, u, kind in rows:
        key = (tuple(c[0] for c in chain), name, t, u, kind)
        groups.setdefault(key, []).append(">".join(str(c[1]) for c in chain))
    return [(" > ".join(dm[c] for c in k[0]), k[1], [x for x in lines if x], k[2], k[3], k[4])
            for k, lines in groups.items()]


def loc_text(side):
    if side is None:
        return "(none)"
    _, _, shows, ranges = side
    return " ".join(shows) + (f"  [{ranges}]" if ranges is not None else "")


class Block:
    """A lexical block of a function (`DW_TAG_lexical_block`), or the function itself (`die` None, depth 0). `code`
    are the concrete DIEs with its code ranges (for a function that was also inlined somewhere, the abstract tree
    gives the blocks and the concrete one their ranges; a block that kept no code has none)."""

    def __init__(self, die, parent, code):
        self.die, self.parent, self.code = die, parent, code
        self.depth = parent.depth + 1 if parent else 0
        self.names = []  # the locals declared directly in it

    def ranges(self):
        out = []
        for c in self.code:
            out += [(int(a, 16), int(b, 16)) for a, b in re.findall(r"\[(0x[0-9a-f]+), (0x[0-9a-f]+)\)",
                                                                     c.attrs.get("ranges", ""))]
            if "low_pc" in c.attrs and "high_pc" in c.attrs:
                out.append((int(first_line(c.attrs["low_pc"]), 16), int(first_line(c.attrs["high_pc"]), 16)))
        return sorted(out)


def block_origin(d, c):
    """The abstract block a concrete one stands for: its own origin, or the parent of its variables' origins
    (as `tools/locals.py` finds it). None for a block without variables."""
    o = d.get(c.ref("abstract_origin"))
    if o is not None:
        return o
    for v in c.children:
        if v.tag in VARS:
            o = d.get(v.ref("abstract_origin"))
            if o is not None and o.parent is not None:
                return o.parent
    return None


def scopes(d, die):
    """The function's own locals (not its parameters, not its inlined calls') as (name, declaration line, rank,
    Block), in declaration order, and its blocks (the function first). With an abstract DIE, its tree has every
    declared local and block, and the concrete blocks only give the code ranges."""
    abstract = d.origin(die)
    code = {}

    def concrete(node):
        for c in node.children:
            if c.tag == "lexical_block":
                o = block_origin(d, c)
                if o is not None:
                    code.setdefault(o.off, []).append(c)
                concrete(c)

    if abstract is not None:
        concrete(die)
    root = Block(None, None, [])
    out, blocks = [], [root]

    def walk(node, block):
        rank = 0
        for c in node.children:
            if c.tag == "variable":
                rank += 1
                s = first_line(d.attr(c, "decl_line"))
                out.append((d.name(c), int(s) if s.isdigit() else 0, rank, block))
                block.names.append(d.name(c))
            elif c.tag == "lexical_block":
                b = Block(c, block, code.get(c.off, []) if abstract is not None else [c])
                blocks.append(b)
                walk(c, b)

    walk(abstract if abstract is not None else die, root)
    out.sort(key=lambda v: (v[1], v[2]))
    return out, blocks


def path(b):
    """The blocks from the function's outermost one down to `b`."""
    out = []
    while b is not None and b.die is not None:
        out.append(b)
        b = b.parent
    return out[::-1]


def overlap(x, xstart, y, ystart):
    """How much two blocks' code ranges overlap, from their functions' starts: the shared bytes over all of
    either's (0 to 1)."""
    rx = [(lo - xstart, hi - xstart) for lo, hi in x.ranges()]
    ry = [(lo - ystart, hi - ystart) for lo, hi in y.ranges()]
    both = sum(max(0, min(a1, b1) - max(a0, b0)) for a0, a1 in rx for b0, b1 in ry)
    total = sum(hi - lo for lo, hi in rx) + sum(hi - lo for lo, hi in ry) - both
    return both / total if total > 0 else 0


def compare_scopes(orig, odie, ours, udie):
    """Where each local both sides have is declared. The original's blocks are paired with ours, one to one: by the
    locals both declare in them first (most shared first), then a block that shares none (its locals renamed, or
    only one side's) by its code range, when at least half of the two blocks' code is shared (relative to the
    functions' starts). A local is misplaced when its block isn't paired with the original's, or a block that
    encloses it on one side is paired with one that doesn't on the other; blocks only one side has around it
    (a draft's named temporary opens one where the original's scope declares nothing) only change the depth.
    Returns the locals as (name, the original's (line, Block), ours, misplaced), in the original's order (locals of
    one name paired in order; one only one side has is `missing:`/`extra:` already), and the blocks with no pair on
    each side (the original's, ours)."""
    a, ablocks = scopes(orig, odie)
    b, bblocks = scopes(ours, udie)
    pairs, used = [], set()
    for name, line, _, block in a:
        j = next((j for j, v in enumerate(b) if v[0] == name and j not in used), None)
        if j is not None:
            used.add(j)
            pairs.append((name, (line, block), (b[j][1], b[j][3])))
    shared = Counter((o[1], u[1]) for _, o, u in pairs)
    ostart, ustart = min(Dwarf.lows(odie)), min(Dwarf.lows(udie))
    cands = []
    for i, x in enumerate(ablocks[1:]):
        for y in bblocks[1:]:
            s, r = shared.get((x, y), 0), overlap(x, ostart, y, ustart)
            if s or r >= 0.8:
                cands.append((-(s / len(set(x.names) | set(y.names)) + 2 * r), i, x, y))
    pair = {ablocks[0]: bblocks[0]}
    for _, _, x, y in sorted(cands, key=lambda c: c[:2]):
        if x not in pair and y not in pair.values():
            pair[x] = y
    back = {y: x for x, y in pair.items()}
    rows, nests = [], {}
    for name, (oline, ob), (uline, ub) in pairs:
        po, pu = path(ob), path(ub)
        own = pair.get(ob) is not ub
        around = [("original", x, pair[x]) for x in po if x in pair and pair[x] not in pu] + \
            [("ours", back[y], y) for y in pu if y in back and back[y] not in po]
        for k in around if not own else []:  # a local in another block prints its own paths
            nests.setdefault(k, []).append(name)
        rows.append((name, (oline, ob), (uline, ub), own, own or bool(around)))
    return rows, nests, [x for x in ablocks if x not in pair], [y for y in bblocks if y not in back]


class LineTable:
    """The lines of a function's addresses, from its line table rows (the original's, or `symbol`'s in our
    object), read when first needed."""

    def __init__(self, path, start=None, stop=None, symbol=None):
        self.args, self.rows = (path, start, stop, symbol), None

    def first(self, ranges):
        """The first line of some code ranges: the first row in them from the function's main file (`line`), or
        failing that the row covering their first address (`file:line` outside the main file: an inline body)."""
        if self.rows is None:
            import lines
            self.rows = [(a, loc.rsplit(":", 2)) for a, loc in lines.row_list(*self.args)]
            self.addrs = [a for a, _ in self.rows]
            self.main = Counter(f for _, (f, _, _) in self.rows).most_common(1)[0][0] if self.rows else ""
        rows = sorted((a, loc) for lo, hi in ranges for a, loc in self.rows if lo <= a < hi)
        line = next((loc[1] for _, loc in rows if loc[0] == self.main and loc[1] != "0"), None)
        if line is not None:
            return line
        k = bisect.bisect_right(self.addrs, ranges[0][0]) - 1
        if k < 0:
            return "?"
        f, line, _ = self.rows[k][1]
        return line if f == self.main else f"{f}:{line}"


def block_text(b, start, table):
    """A block as `{LINE +lo..+hi}`: its first line (`LineTable.first`) and its first code range from the
    function's start (`+N` more ranges), `{no code}` for an abstract block that kept none."""
    rs = b.ranges()
    if not rs:
        return "{no code}"
    more = f" +{len(rs) - 1}" if len(rs) > 1 else ""
    return f"{{{table.first(rs)} +{rs[0][0] - start:#x}..+{rs[0][1] - start:#x}{more}}}"


def scope_text(b, start, table):
    return f"depth {b.depth}  " + (" > ".join(block_text(x, start, table) for x in path(b)) or "(function)")


def demangle(names):
    """Names demangled without their parameters, for printing."""
    names = sorted(set(names))
    out = subprocess.run(["llvm-cxxfilt", "-p"], input="\n".join(names), capture_output=True, text=True).stdout
    return dict(zip(names, out.split("\n")))


def sp(offs):
    return ",".join(f"sp+{o:#x}" for o in sorted(offs)) or "-"


def our_functions(path):
    """Our object's concrete subprograms by name (linkage name for C++), from a full dump (objects are small)."""
    d = Dwarf(path)
    parse(subprocess.run(["llvm-dwarfdump", "--debug-info", path], capture_output=True, text=True).stdout, d.dies)
    funcs = {}
    for die in list(d.dies.values()):
        if die.tag == "subprogram" and ("low_pc" in die.attrs or "ranges" in die.attrs):
            funcs.setdefault(d.name(die), die)
    return d, funcs


def call_lines(cs, dm):
    """The inlined calls' differences, one line each (repeats counted: the same difference inside every copy of
    an inline body is one)."""
    out = []
    for (kind, path, name, oline, uline, est), k in Counter(cs).items():
        s = f"    call {kind:7}  {dm[name]}{f' x{k}' if k > 1 else ''}  "
        if kind == "missing":
            s += f"line {oline}" + (f" (ours ~{est})" if est is not None else "")
        elif kind == "extra":
            s += f"ours line {uline}" + (f" (original ~{est})" if est is not None else "")
        else:
            s += f"line {oline}" + (f" (ours ~{est})" if est is not None else "") + f", ours line {uline}"
        out.append(s + ("  in " + " > ".join(dm[p] for p in path) if path else ""))
    return out


def call_notes(cs, dm):
    notes = []
    for kind in ("missing", "extra", "moved"):
        n = Counter(dm[c[2]] for c in cs if c[0] == kind)
        if n:
            notes.append(f"calls-{kind}:" + ",".join(f"{k}x{v}" if v > 1 else k for k, v in sorted(n.items())))
    return notes


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary", help="the original libGTASA.so")
    ap.add_argument("obj", help="our object, compiled with -g (build/cc/...)")
    ap.add_argument("-f", dest="names", action="append", help="only this function (mangled; repeatable)")
    ap.add_argument("-a", "--all", action="store_true", help="also print the functions that agree")
    ap.add_argument("-v", "--verbose", action="store_true",
                    help="print both lists of locals with their lines (and with --frame, every stack local)")
    ap.add_argument("--no-calls", dest="calls", action="store_false", help="don't compare the inlined calls")
    ap.add_argument("--frame", action="store_true", help="also compare the locals' stack offsets")
    ap.add_argument("--loclists", action="store_true",
                    help="also compare the shapes of the locals' location lists (constants, registers, slots)")
    ap.add_argument("--inlined", action="store_true",
                    help="also compare the location-list shapes of the inlined calls' parameters and locals")
    ap.add_argument("--types", action="store_true",
                    help="also compare the types of the parameters and locals, the inlined calls' included")
    ap.add_argument("--scopes", action="store_true",
                    help="also compare the lexical blocks the locals are declared in (depth, which block)")
    args = ap.parse_args()
    m = elfmodel.load(args.binary)
    addr = {s.name: s.value & ~1 for s in m.symtab if s.type == "FUNC" and s.size}
    size = {s.name: s.size for s in m.symtab if s.type == "FUNC" and s.size}
    orig = Dwarf(args.binary)
    ours, funcs = our_functions(args.obj)
    for n in args.names or sorted(funcs):
        odie = orig.lookup(addr[n]) if n in addr else None
        if n not in funcs or odie is None:
            print(f"{n}\tno DWARF")
            continue
        notes, ua, ub = compare(orig, odie, ours, funcs[n])
        cs = compare_calls(orig, odie, ours, funcs[n]) if args.calls else []
        ilocs, paired = [], []
        if args.inlined or args.types:
            bases = (addr[n], min(Dwarf.lows(funcs[n])))
            paired = pair_calls(orig, odie, ours, funcs[n], bases)
        if args.inlined:
            ilocs = compare_inlined_loclists(orig, ours, paired)
        tys = compare_types(orig, odie, ours, funcs[n], paired) if args.types else []
        rows, shift = compare_frame(orig, odie, ours, funcs[n]) if args.frame else ([], 0)
        moved = [r for r in rows if r[4] and {o + shift for o in r[2]} != r[3]]
        dm = demangle([c[2] for c in cs] + [p for c in cs for p in c[1]] + [s for r in rows for s in r[0]]
                      + [c[0] for r in ilocs + tys for c in r[0]])
        notes += call_notes(cs, dm)
        if shift:
            notes.append(f"frame-shift:{shift:+d}")
        if moved:
            notes.append(f"frame:{len(moved)}")
        locs = compare_loclists(orig, odie, ours, funcs[n]) if args.loclists else []
        if any(r[3] for r in locs):
            notes.append("loclists:" + ",".join(r[0] for r in locs if r[3]))
        igroups = inlined_loc_groups(ilocs, dm)
        if igroups:
            notes.append("inlined-loclists:" + ",".join(dict.fromkeys(f"{g[0].split(' > ')[-1]}.{g[1]}"
                                                                      for g in igroups)))
        tgroups = type_groups(tys, dm)
        for kind in ("types", "consts", "typedefs"):
            ns = [f"{g[0].split(' > ')[-1]}.{g[1]}" if g[0] else g[1] for g in tgroups if g[5] == kind]
            if ns:
                notes.append(f"{kind}:" + ",".join(dict.fromkeys(ns)))
        scs, nests, bmiss, bextra = compare_scopes(orig, odie, ours, funcs[n]) if args.scopes else ([], {}, [], [])
        if any(r[4] for r in scs):
            notes.append("scopes:" + ",".join(r[0] for r in scs if r[4]))
        if bmiss:
            notes.append(f"blocks-missing:{len(bmiss)}")
        if bextra:
            notes.append(f"blocks-extra:{len(bextra)}")
        if not notes and not args.all:
            continue
        print(f"{n}\t" + ("\t".join(notes) if notes else "OK"))
        if args.verbose:
            print("    original: " + " ".join(f"{v.name}:{v.line}" for v in ub))
            print("    ours:     " + " ".join(f"{v.name}:{v.line}" for v in ua))
        for s in call_lines(cs, dm):
            print(s)
        for scope, name, o, u, _ in rows if args.verbose else moved:
            print(f"    frame  original {sp(o):12}  ours {sp(u):12}  " + ".".join([dm[s] for s in scope] + [name]))
        for name, o, u, differs in locs:
            if differs or args.verbose:
                line = f":{o[0]}" if o and o[0] else ""
                print(f"    loc{'!' if differs else ' '} {name}{line}\n          original {loc_text(o)}\n"
                      f"          ours     {loc_text(u)}")
        for label, name, lines, o, u in igroups:
            print(f"    inl!  {label}@{','.join(lines)}: {name}\n          original {o}\n          ours     {u}")
        for label, name, lines, o, u, kind in tgroups:
            where = f"{label}@{','.join(lines)}: " if label else ""
            only = {"typedefs": "  (typedef only)", "consts": "  (const only)"}.get(kind, "")
            print(f"    type!  {where}{name}: original {o} / ours {u}{only}")
        if args.scopes and (args.verbose or any(r[4] for r in scs) or bmiss or bextra):
            ostart, ustart = addr[n], min(Dwarf.lows(funcs[n]))
            ot, ut = LineTable(args.binary, ostart, ostart + size[n]), LineTable(args.obj, symbol=n)

            def block(b, side):
                start, t = (ostart, ot) if side == "original" else (ustart, ut)
                return f"{block_text(b, start, t)} (depth {b.depth}: {','.join(b.names)})"

            for name, o, u, own, _ in scs:
                if own or args.verbose:
                    print(f"    scope{'!' if own else ' '} {name}:{o[0]}\n"
                          f"          original {scope_text(o[1], ostart, ot)}\n"
                          f"          ours     {scope_text(u[1], ustart, ut)}")
            for (side, x, y), names in nests.items():
                says = ("encloses them", "doesn't") if side == "original" else ("doesn't", "encloses them")
                print(f"    nest!  {','.join(names)}\n          original {block(x, 'original')} {says[0]}\n"
                      f"          ours     {block(y, 'ours')} {says[1]}")
            for kind, blocks, start, t in (("missing", bmiss, ostart, ot), ("extra", bextra, ustart, ut)):
                for b in blocks:
                    print(f"    block {kind:7}  {'' if kind == 'missing' else 'ours '}depth {b.depth}  "
                          f"{block_text(b, start, t)}: {','.join(b.names)}")


if __name__ == "__main__":
    sys.exit(main())
