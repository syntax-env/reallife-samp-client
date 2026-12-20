#!/usr/bin/env python3
"""Split the decompilation into chunks, one GitHub issue each (docs/workflow.md).

    python tools/chunks.py                 # write config/chunks.csv (keeps issue numbers already recorded)
    python tools/chunks.py --show N        # print chunk N's issue title and body
    python tools/chunks.py --create        # create the issues that don't exist yet with gh, record their numbers
    python tools/chunks.py --naming --show N    # print chunk N's naming issue
    python tools/chunks.py --naming --create    # create the naming issues of chunks with a decompiled unit
    python tools/chunks.py --intent --show N    # print chunk N's intent issue
    python tools/chunks.py --intent --create    # create the intent issues of chunks with a decompiled unit
    python tools/chunks.py --arm64 --show N     # print chunk N's arm64 issue
    python tools/chunks.py --arm64 --create     # create the arm64 issues of chunks with a unit that doesn't link
    python tools/chunks.py --arm64 --update     # rewrite the open arm64 issues' bodies (fresh tables, new wording)

Units of the counted areas (game, RenderWare, platform; config/units.csv) are grouped by directory, in link order,
into chunks of up to CAP bytes of code, so each fits one pull request. A unit bigger than that is a chunk of its own.
Units without code count as MIN_WEIGHT. Header chunks (HEADER_CHUNKS) come first: the shared classes most units
need, so unit pull requests don't all edit the same headers.

Each unit chunk also gets a naming issue (--naming): replacing the magic numbers of its decompiled units with names,
once at least one of them builds from src/. Its number goes in the naming_issue column. Likewise an intent issue
(--intent): reviewing the decompiled units so the code says what it means without changing a byte, in the
intent_issue column. And an arm64 issue (--arm64): making the chunk's units link from source in the arm64 build, for
chunks with a row in config/nonmatching-arm64.csv, in the arm64_issue column, and for third-party libraries with one
(`--show zlib-1.1.3`), in config/thirdparty.csv's arm64_issue column, as they're in no chunk. Run `make report-arm64`
first: the issues list each unit's matching functions from build/arm64/report.json, or funcdiff for units it doesn't
count.
"""
import argparse
import csv
import functools
import json
import os
import re
import subprocess
import sys

CAP = 20000
GOOD_FIRST = 2000  # chunks smaller than this get "good first issue"
MIN_WEIGHT = 256
AREAS = ("game", "renderware", "platform")
REPO = "Almamu/gtasa-android-matching"
CHUNKS = "config/chunks.csv"
SRC = "src"
ARM64_UNITS = "config/units-arm64.csv"
ARM64_LIST = "config/nonmatching-arm64.csv"
ARM64_REPORT = "build/arm64/report.json"
ARM64_BIN = "lib/arm64-v8a/libGTASA.so"
THIRDPARTY = "config/thirdparty.csv"

HEADER_CHUNKS = [
    ("Headers: maths", "Code/Maths",
     "`CVector`, `CVector2D`, `CMatrix`, `CQuaternion`, `CRect` and the maths helpers, with their inline functions."),
    ("Headers: RenderWare types", "RWMBR/SDK",
     "The RenderWare types the game uses: `plcore` (`RwV3d`, `RwRGBA`, `RwMatrix`, ...), textures, frames, "
     "`RpClump`/`RpAtomic`, materials and the plugin structures."),
    ("Headers: entity hierarchy", "Code/Core, Code/Peds, Code/Vehicles",
     "`CPlaceable`, `CEntity`, `CPhysical`, `CBuilding`, `CObject`, `CPed`, `CVehicle` (and `CAutomobile`, "
     "`CBike`, ...), with their virtual function tables in order."),
    ("Headers: core systems", "Code/Core, Code/Renderer, Code/ModelInfo",
     "`CPool`/`CPools`, `CTimer`, `CGeneral`, `CStreaming`, `CWorld`, `CModelInfo` and the model info classes."),
    ("Headers: tasks and events", "Code/Task, Code/Event",
     "`CTask`, `CTaskSimple`, `CTaskComplex`, `CEvent`, `CEventGroup` and the task and event managers."),
    ("Headers: audio", "Code/Audio",
     "`CAESound`, `CAEAudioEntity`, `CAEAudioHardware`, `CAESoundManager` and the audio entities' bases."),
]


def directory(source):
    parts = source.split("/")
    if parts[0] == "RWMBR":
        return "/".join(parts[:3]) if len(parts) > 3 else "/".join(parts[:-1])  # RWMBR/SDK/src, .../world, ...
    return "/".join(parts[:2]) if len(parts) > 2 else parts[0]


def plan(units):
    by_dir = {}
    for u in units:
        if u["area"] in AREAS and u["source"]:
            by_dir.setdefault(directory(u["source"]), []).append(u)
    chunks = []
    for d in sorted(by_dir, key=lambda d: int(by_dir[d][0]["order"])):
        cur, weight = [], 0
        parts = []
        for u in sorted(by_dir[d], key=lambda u: int(u["order"])):
            w = max(int(u["text_bytes"] or 0), MIN_WEIGHT)
            if w > CAP:  # a chunk of its own, without cutting the run of small ones
                parts.append([u])
                continue
            if cur and weight + w > CAP:
                parts.append(cur)
                cur, weight = [], 0
            cur.append(u)
            weight += w
        if cur:
            parts.append(cur)
        for i, part in enumerate(parts, 1):
            title = f"Decompile {d}" + (f" ({i}/{len(parts)})" if len(parts) > 1 else "")
            if len(part) == 1:
                title = f"Decompile {part[0]['source']}"
            chunks.append((title, d, part))
    return chunks


def done(u):
    return os.path.isfile(os.path.join(SRC, u["source"]))


def body(title, d, part, header=None):
    if header:
        dirs = ", ".join(f"`src/{x}`" for x in d.split(", "))
        return f"""Shared headers (under {dirs}): {header}

Hand-write them at the original paths, from the generated reference headers (`build/dwarf-headers`, see
`docs/headers.md`), keeping only what's right and needed: member layouts, virtual function order, inline functions
in the shape that matches. Headers that units already have under `src/` are partial; complete them rather than
starting over.

Done when the headers compile on their own, `tools/dwarf2h.py --check` style layout asserts pass for the classes,
and `make` still reports the library identical.

{WORKFLOW}"""
    rows = "\n".join(f"| {'x' if done(u) else ' '} | `{u['source']}` | {int(u['text_bytes'] or 0):,} | {u['order']} |"
                     for u in part)
    total = sum(int(u["text_bytes"] or 0) for u in part)
    return f"""Decompile these units of `{d}` ({total:,} bytes of code):

| Done | Source | Code bytes | Link order |
|---|---|---|---|
{rows}

Each one goes to `src/<source>`, with the headers it needs (hand-written, at the original paths). A unit is done when
`make` reports `build/libGTASA.so` identical to the original with it built from source; `make diff` shows which of
its functions differ. Units already done are ticked.

Code that matches but probably isn't the original's (a permuter-found order, an empty `__asm__` barrier...) gets a
`// FAKEMATCH: <why>` comment and a `cleanup` issue (`docs/workflow.md`).

{WORKFLOW}"""


def naming_title(title):
    return "Name constants in " + title.removeprefix("Decompile ")


def naming_body(issue, part):
    rows = "\n".join(f"| {'x' if done(u) else ' '} | `{u['source']}` |" for u in part)
    return f"""Give names to the magic numbers in the decompiled units of chunk #{issue}: enum values, flags,
indices, IDs and struct members that the source still spells as literals or offsets.

| Decompiled | Source |
|---|---|
{rows}

Only units under `src/` (ticked) can be named yet; this issue stays open until the chunk is decompiled and named.

- **Names from the DWARF first**: enums and their values are in the generated headers (`build/dwarf-headers`, see
  `docs/headers.md`) or `llvm-dwarfdump --name=...`. Use them where the type says so (`HIDMapping`,
  `CTouchInterface::WidgetIDs`, `VehicleType`, `eWeaponType`...).
- **Invented names are marked**: when the DWARF has no name (stat indices, menu screen IDs, font styles, members of
  types the DWARF leaves empty), pick a descriptive one from how the value is used and mark it
  `// name ours, not the original's (unconfirmed)` where it's defined.
- Put enums and defines in the header where the type or the function that takes them lives, not in the `.cpp`.
- Names don't change code: `make` must still report the library identical.
- Not from gta-reversed or re3: names come from the binary's DWARF or from us (`CLAUDE.md`).

{WORKFLOW}"""


def intent_title(title):
    return "Clean up for intent: " + title.removeprefix("Decompile ")


def intent_body(issue, part):
    rows = "\n".join(f"| {'x' if done(u) else ' '} | `{u['source']}` |" for u in part)
    return f"""Review the decompiled units of chunk #{issue} so the code says what it means. Matching source can still
read like a translation of the assembly; make it read like the original program, without changing a byte.

| Decompiled | Source |
|---|---|
{rows}

Only units under `src/` (ticked) can be reviewed yet; this issue stays open until the chunk is decompiled and reviewed.

What to look for:
- **Unions and variant fields used by their meaning.** `CCutsceneObject` keeps `m_boneIndex` or `m_pFrame` in one
  union, and `m_pObj` says which: a bone of `m_pObj` when it's set, a frame when it isn't. Code that tests
  `if (m_boneIndex)` to mean "attached to something", or reads one member where the other is meant, should use the
  one the logic means (or the class's accessor, such as `IsAttachedToMatrix()`).
- **Accessors and inline helpers where the class has them**, instead of raw member pokes, casts to `uint8 *` or
  offset arithmetic (`*(int32 *)((uint8 *)p + 0x40)` becomes the member).
- **Types that say what a value is**: `bool` for flags, the enum type for enum values, a pointer type instead of an
  integer holding an address.
- **Control flow that reads naturally**: no leftover `goto`s, double negations or inverted tests the bytes don't
  need.
- **Short comments** on logic that isn't obvious (what a state machine's cases mean, why a flag is set). Bugs in the
  original stay, with `// original bug: ...`.

Rules:
- **Bytes and DWARF don't change**: `make` must still report the library identical, and the DWARF's names and types
  of locals and parameters stay (`tools/dwcmp.py`). Many spellings compile the same on armv7 but not on arm64 (an
  `int32` and a pointer in one union have different widths there): when two spellings tie, check them against the
  arm64 build (`lib/arm64-v8a/libGTASA.so`, with DWARF) and keep the one it agrees with.
- **Shape evidence wins**: don't undo a shape the line table or DWARF backs (operand order, statement order, a
  local's scope) to make the code read better. `// FAKEMATCH` code belongs to its `cleanup` issue; leave it here.
- Magic numbers have their own `naming` issue, and the original's identifiers (the DWARF's) aren't renamed.
- Not from gta-reversed or re3: intent comes from the binary, its DWARF and the code itself (`CLAUDE.md`).

{WORKFLOW}"""


def funcdiff_counts(obj):
    """(functions matching, functions) of an arm64 object, for units the report doesn't count."""
    out = subprocess.run([sys.executable, "tools/funcdiff.py", ARM64_BIN, f"build/arm64/cc/{obj}", "-q"],
                         capture_output=True, text=True).stdout
    m = re.search(r"(\d+)/(\d+) functions match", out)
    return (int(m[1]), int(m[2])) if m else (0, 0)


@functools.lru_cache(maxsize=None)
def arm64_units():
    """{source: (object, what differs, functions matching, functions)} of the units that don't link from source."""
    with open(ARM64_UNITS) as f:
        sources = {r["object"]: r["source"] for r in csv.DictReader(f)}
    if not os.path.exists(ARM64_REPORT):
        sys.exit(f"{ARM64_REPORT} is missing: run make report-arm64")
    with open(ARM64_REPORT) as f:
        measures = {u["name"]: u["measures"] for u in json.load(f)["units"]}
    out = {}
    with open(ARM64_LIST) as f:
        for r in csv.DictReader(f):
            source = sources[r["object"]]
            # the report's names leave out the source's first folders (Code/, RWMBR/SDK/)
            parts = source.split("/")
            m = next((measures[n] for n in ("/".join(parts[i:]) for i in range(len(parts))) if n in measures), {})
            counts = (m["matched_functions"], m["total_functions"]) if m else funcdiff_counts(r["object"])
            out[source] = (r["object"], r["note"].removeprefix("differs: "), *counts)
    return out


def arm64_table(sources):
    todo = arm64_units()
    rows = []
    for source in sources:
        _, sections, matched, total = todo[source]
        sections = "whole file" if ".debug_info" in sections else sections
        rows.append(f"| `{source}` | {matched}/{total} | {sections} |")
    return f"""| Source | Functions matching | What differs when it links alone |
|---|---|---|
{chr(10).join(rows)}

The counts are from when this issue was last updated. A unit can have every function matching and still not link: its
strings, tables or symbols differ."""


def arm64_title(title):
    return "Match on arm64: " + title.removeprefix("Decompile ")


def arm64_body(issue, part):
    table = arm64_table([u["source"] for u in part if u["source"] in arm64_units()])
    return f"""Make these units of chunk #{issue} link from source in the arm64 build. They all match on armv7, and
each still comes from its piece of `lib/arm64-v8a/libGTASA.so` (`config/nonmatching-arm64.csv`):

{table}

Most differences come from declarations rather than from the code. armv7 can't see these, so they're worth checking first:
- **Types that need an arm64 version**: a member or local that's an `int32` or a padding array in our source where the
  arm64 DWARF has a pointer or a `u_native`, which moves every member after it.
- **Wrong virtual declarations**: a signature, slot order or in-class body that armv7's bytes didn't pin down.
- **Constructors the original doesn't have**: one that's declared or defined in our headers and adds code or symbols.

{ARM64_STEPS}

Rules:
- **armv7 must stay identical**: CI's `armv7` and `arm64` checks build the two, so a change has to leave `make` and `make
  ARCH=arm64` identical.
- **Both architectures come from one source.** Find how the original did it from the two DWARFs (a typedef such as
  `u_native`, the real pointer type). Don't add `#ifdef`s or `#pragma pack`s the original didn't have.
- A workaround gets `// FAKEMATCH: <why>` and a `cleanup` issue, as on armv7. Not from gta-reversed or re3 (`CLAUDE.md`).

{ARM64_WORKFLOW}"""


def thirdparty_libraries():
    """[(library, config/thirdparty.csv row, sources that don't link)], only libraries with some."""
    with open(THIRDPARTY) as f:
        rows = list(csv.DictReader(f))
    todo = arm64_units()
    out = []
    for r in rows:
        match = (lambda s: s.startswith(r["source"])) if r["source"].endswith("/") else (lambda s: s == r["source"])
        sources = sorted(s for s in todo if match(s))
        if sources:
            out.append((r["path"].split("/")[0], r, sources))
    return out


def thirdparty_title(library):
    return f"Match on arm64: third-party {library}"


def thirdparty_body(library, sources):
    return f"""Make these units of `thirdparty/{library}` link from source in the arm64 build. They match on armv7, and
each still comes from its piece of `lib/arm64-v8a/libGTASA.so` (`config/nonmatching-arm64.csv`):

{arm64_table(sources)}

This library isn't decompiled: it's built from upstream's source with our changes applied (`docs/third-party.md`), so
the fix is in how it's built rather than in a rewrite:
- **Flags**: its row in `config/thirdparty.csv`, and the `--lib` flags in `tools/cc.sh`. armv7's flags were recovered
  for armv7, and arm64 may differ.
- **Source**: a difference the original's build had. A vendored file changes only together with its patch in
  `thirdparty/patches/` and `VENDOR.md` (`docs/third-party.md#vendored-copies`), and `tools/verify-thirdparty.sh` has
  to keep passing.

{ARM64_STEPS}

**armv7 must stay identical**: CI's `armv7` and `arm64` checks build the two, so a change has to leave `make` and `make
ARCH=arm64` identical. Not from gta-reversed or re3 (`CLAUDE.md`).

{ARM64_WORKFLOW}"""


ARM64_STEPS = """To work on a unit:
- `make compile ARCH=arm64`, then `make diff ARCH=arm64`, or `tools/funcdiff.py lib/arm64-v8a/libGTASA.so
  build/arm64/cc/<object> -v -f MANGLED` for one function. `tools/idiff.py`, `tools/anno.py` and `tools/locals.py`
  take the arm64 binary too, and `llvm-dwarfdump --name=X lib/arm64-v8a/libGTASA.so` shows a type's layout there.
- `make split ARCH=arm64`, then `tools/arm64link.py <object>` shows whether a unit links and which sections differ.
- `tools/arm64link.py --write` removes the rows of the units that link now (a header fix often fixes other units too),
  and `make ARCH=arm64` must then report the library identical. Commit the list with the fix."""

ARM64_WORKFLOW = """**Workflow** (`docs/workflow.md#claims`): comment on this issue to claim it, then open a pull request titled
`#N: ...`. Say `Part of #N` while the table above has units left, and `Closes #N` with the last one."""


WORKFLOW = """**Workflow** (`docs/workflow.md`): comment on this issue to claim it, then open a pull request that references
it. Partial progress is welcome as a draft PR: a unit only goes under `src/` once it matches. See `CLAUDE.md` and
`docs/source-layout.md#the-build` for the build."""


def load_existing():
    try:
        with open(CHUNKS) as f:
            return {r["title"]: r for r in csv.DictReader(f)}
    except OSError:
        return {}


def rows_for(units):
    rows = []
    for i, (title, d, text) in enumerate(HEADER_CHUNKS, 1):
        rows.append({"id": f"H{i}", "title": title, "directory": d, "units": "", "code_bytes": 0, "header": text})
    for i, (title, d, part) in enumerate(plan(units), 1):
        rows.append({"id": str(i), "title": title, "directory": d, "units": " ".join(u["order"] for u in part),
                     "code_bytes": sum(int(u["text_bytes"] or 0) for u in part), "header": ""})
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--units", default="config/units.csv")
    ap.add_argument("--show", metavar="ID")
    ap.add_argument("--create", action="store_true")
    ap.add_argument("--update", action="store_true", help="with --arm64: rewrite the bodies of the issues it opened")
    ap.add_argument("--naming", action="store_true", help="the naming issues instead of the decompilation ones")
    ap.add_argument("--intent", action="store_true", help="the intent issues instead of the decompilation ones")
    ap.add_argument("--arm64", action="store_true", help="the arm64 issues instead of the decompilation ones")
    args = ap.parse_args()
    with open(args.units) as f:
        units = list(csv.DictReader(f))
    by_order = {u["order"]: u for u in units}
    existing = load_existing()
    rows = rows_for(units)
    for r in rows:
        r["issue"] = existing.get(r["title"], {}).get("issue", "")
        r["naming_issue"] = existing.get(r["title"], {}).get("naming_issue", "")
        r["intent_issue"] = existing.get(r["title"], {}).get("intent_issue", "")
        r["arm64_issue"] = existing.get(r["title"], {}).get("arm64_issue", "")

    def render(r):
        part = [by_order[o] for o in r["units"].split()]
        return body(r["title"], r["directory"], part, r["header"] or None)

    kind = "naming" if args.naming else "intent" if args.intent else "arm64" if args.arm64 else None
    if kind:
        title_of, body_of, color, desc = {
            "naming": (naming_title, naming_body, "5319e7", "Give magic numbers their names"),
            "intent": (intent_title, intent_body, "bfd4f2", "Make decompiled code say what it means, bytes unchanged"),
            "arm64": (arm64_title, arm64_body, None, None),  # the label exists
        }[kind]
        col = kind + "_issue"
        todo = arm64_units() if kind == "arm64" else None

        def ready(r):
            sources = [by_order[o]["source"] for o in r["units"].split()]
            if kind == "arm64":
                return any(s in todo for s in sources)
            return any(done(by_order[o]) for o in r["units"].split())

        def kind_render(r):
            return body_of(r["issue"], [by_order[o] for o in r["units"].split()])

        libraries = thirdparty_libraries() if kind == "arm64" else []
        if args.show:
            for library, _, sources in libraries:
                if library == args.show:
                    print(thirdparty_title(library) + "\n\n" + thirdparty_body(library, sources))
                    return 0
            r = next(r for r in rows if r["id"] == args.show)
            print(title_of(r["title"]) + "\n\n" + kind_render(r))
            return 0
        if args.update:
            if kind != "arm64":
                sys.exit("--update is for --arm64")
            edits = [(r[col], kind_render(r)) for r in rows if r[col] and ready(r)]
            for r in rows:
                if r[col] and not ready(r):
                    print(f"#{r[col]}: no units left, close it")
            edits += [(row["arm64_issue"], thirdparty_body(library, sources)) for library, row, sources in libraries
                      if row.get("arm64_issue")]
            for number, text in edits:
                subprocess.run(["gh", "issue", "edit", number, "-R", REPO, "--body", text], check=True,
                               capture_output=True)
            print(f"{len(edits)} arm64 issues updated")
            return 0
        if args.create:
            if color:
                subprocess.run(["gh", "label", "create", kind, "-R", REPO, "--color", color, "--description", desc,
                                "--force"], check=True, capture_output=True)
            for r in rows:
                if r["header"] or r[col] or not ready(r):
                    continue
                area = by_order[r["units"].split()[0]]["area"]
                out = subprocess.run(["gh", "issue", "create", "-R", REPO, "--title", title_of(r["title"]),
                                      "--body", kind_render(r), "--label", kind, "--label", f"area: {area}"],
                                     check=True, capture_output=True, text=True).stdout.strip()
                r[col] = out.rsplit("/", 1)[-1]
                print(f"{r['id']}: #{r[col]} {title_of(r['title'])}")
                write(rows)
            for library, row, sources in libraries:
                if row.get("arm64_issue"):
                    continue
                out = subprocess.run(["gh", "issue", "create", "-R", REPO, "--title", thirdparty_title(library),
                                      "--body", thirdparty_body(library, sources), "--label", "arm64",
                                      "--label", "thirdparty"],
                                     check=True, capture_output=True, text=True).stdout.strip()
                row["arm64_issue"] = out.rsplit("/", 1)[-1]
                print(f"{library}: #{row['arm64_issue']} {thirdparty_title(library)}")
                write_thirdparty(row)
        write(rows)
        n = sum(1 for r in rows if r[col])
        waiting = sum(1 for r in rows if not r["header"] and ready(r))
        print(f"{CHUNKS}: {n} {kind} issues, {waiting} chunks with work for them")
        return 0

    if args.show:
        r = next(r for r in rows if r["id"] == args.show)
        print(r["title"] + "\n\n" + render(r))
        return 0
    if args.create:
        labels = {"H": "headers"}
        for name, color, desc in (("headers", "1d76db", "Shared headers"), ("decomp", "0e8a16", "Decompilation chunk"),
                                  ("area: game", "c5def5", ""), ("area: renderware", "f9d0c4", ""),
                                  ("area: platform", "fef2c0", "")):
            subprocess.run(["gh", "label", "create", name, "-R", REPO, "--color", color, "--description", desc,
                            "--force"], check=True, capture_output=True)
        for r in rows:
            if r["issue"]:
                continue
            area = by_order[r["units"].split()[0]]["area"] if r["units"] else None
            label = ["headers"] if r["header"] else ["decomp", f"area: {area}"]
            if not r["header"] and int(r["code_bytes"]) < GOOD_FIRST:
                label.append("good first issue")
            out = subprocess.run(["gh", "issue", "create", "-R", REPO, "--title", r["title"], "--body", render(r),
                                  *sum((["--label", x] for x in label), [])],
                                 check=True, capture_output=True, text=True).stdout.strip()
            r["issue"] = out.rsplit("/", 1)[-1]
            print(f"{r['id']}: #{r['issue']} {r['title']}")
            write(rows)  # after each, so an interruption doesn't lose the numbers
    write(rows)
    n_units = sum(len(r["units"].split()) for r in rows)
    print(f"{CHUNKS}: {len(HEADER_CHUNKS)} header chunks, {len(rows) - len(HEADER_CHUNKS)} unit chunks "
          f"({n_units} units), {sum(1 for r in rows if r['issue'])} with issues")
    return 0


def write_thirdparty(row):
    """Record a library's arm64 issue, keeping the other rows as they are."""
    with open(THIRDPARTY) as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        r["arm64_issue"] = row["arm64_issue"] if r["path"] == row["path"] else r.get("arm64_issue", "")
    with open(THIRDPARTY, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["source", "path", "flags", "arm64_issue"], lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def write(rows):
    with open(CHUNKS, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["id", "title", "directory", "units", "code_bytes", "issue", "naming_issue",
                                           "intent_issue", "arm64_issue"],
                           extrasaction="ignore", lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


if __name__ == "__main__":
    sys.exit(main())
