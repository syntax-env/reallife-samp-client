#!/usr/bin/env python3
"""Generate C/C++ headers from the DWARF in the original binary.

    dwarf2h.py lib/armeabi-v7a/libGTASA.so [-o build/dwarf-headers] [--check]

Reads `llvm-dwarfdump --debug-info` as a stream (much faster than pyelftools), extracts every type, global and
function declared in the project's own files, merges the copies from all compile units, and writes one header per
original file, mirroring the original tree:

    C:/Projects/GTASANew/Code/...   -> Code/...
    C:/Projects/GTASANew/RWMBR/...  -> RWMBR/...
    C:/Projects/OSWrapper/...       -> OSWrapper/...

Declarations that were in a source file (types local to a .cpp, functions and globals defined there) go to
`<file>.cpp.h`. Types from the NDK become #includes. Within a header, declarations are in original line order.

Not recoverable from DWARF: macros, inline function bodies, default arguments, and the original #include structure
(includes are derived from what each header uses). Template definitions are rebuilt by comparing their instances.
See docs/headers.md.

--check compiles every header on its own and a layout check (sizeof/offsetof static_asserts against the DWARF) for
every complete type, instantiates each rebuilt template with every argument list in the DWARF and checks that
instance's layout, and prints a summary.

The merged model is cached in build/.cache.
"""
import argparse
import collections
import os
import pickle
import posixpath
import re
import subprocess
import sys

# ---------------------------------------------------------------------------------------------------------------------
# Paths

PROJECT_ROOTS = [
    ("c:/projects/gtasanew/code/", "Code/"),
    ("c:/projects/gtasanew/rwmbr/", "RWMBR/"),
    ("c:/projects/gtasanew/oswrapper/", "OSWrapper/"),
    ("c:/projects/gtasanew/sc/", "SC/"),
    ("c:/projects/oswrapper/", "OSWrapper/"),
]
SYSTEM_ROOTS = [
    "c:/nvpack/android-ndk-r15c/sources/cxx-stl/llvm-libc++/include/",
    "c:/nvpack/android-ndk-r15c/sources/cxx-stl/llvm-libc++abi/include/",
    "c:/nvpack/android-ndk-r15c/sources/android/support/include/",
    "c:/nvpack/android-ndk-r15c/sysroot/usr/include/arm-linux-androideabi/",
    "c:/nvpack/android-ndk-r15c/sysroot/usr/include/",
]
HEADER_EXTS = (".h", ".hpp", ".hh", ".inl")


def norm_path(p):
    return posixpath.normpath(p.replace("\\", "/"))


def classify(path):
    """('project', output path) | ('system', include name) | ('other', None) for a normalised path."""
    low = path.lower()
    for root, out in PROJECT_ROOTS:
        if low.startswith(root):
            rel = path[len(root):]
            if not rel.lower().endswith(HEADER_EXTS):
                rel += ".h"
            return "project", out + rel
    for root in SYSTEM_ROOTS:
        if low.startswith(root):
            return "system", path[len(root):]
    if "/toolchains/" in low and "/include/" in low:  # clang's own headers (stddef.h, arm_neon.h, ...)
        return "system", path[low.rindex("/include/") + len("/include/"):]
    return "other", None


# ---------------------------------------------------------------------------------------------------------------------
# Parsing llvm-dwarfdump output


class Die:
    __slots__ = ("off", "tag", "attrs", "children", "parent")

    def __init__(self, off, tag, parent):
        self.off, self.tag, self.attrs, self.children, self.parent = off, tag, {}, [], parent

    def get(self, name, default=None):
        return self.attrs.get(name, default)

    def __repr__(self):
        return f"<{self.tag} {self.attrs.get('DW_AT_name')} @{self.off:#x}>"


ESCAPE_RE = re.compile(r"\\(.)")


def parse_value(raw):
    # raw is the text inside the outer parentheses
    if raw.startswith('"') and raw.endswith('"'):
        return raw[1:-1]
    if raw.startswith("0x"):
        sp = raw.find(" ")
        if sp > 0 and raw[sp + 1:sp + 2] == '"':  # reference: 0x0000abcd "type name"
            return int(raw[:sp], 16)
        try:
            return int(raw, 16)
        except ValueError:
            return raw
    if raw == "true":
        return True
    if raw[:1].isdigit() or raw[:1] == "-" and raw[1:2].isdigit():
        try:
            return int(raw)
        except ValueError:
            pass
    return raw


def iter_cus(path):
    """Yield the top DIE of each compile unit, with its tree and an offset index."""
    proc = subprocess.Popen(["llvm-dwarfdump", "--debug-info", path], stdout=subprocess.PIPE,
                            encoding="utf-8", errors="replace", bufsize=1 << 20)
    stack = []
    cu = None
    index = {}
    cur = None
    for line in proc.stdout:
        if line.startswith("0x"):
            colon = line.index(":")
            rest = line[colon + 1:]
            body = rest.lstrip(" ")
            if body.startswith("Compile Unit"):
                if cu is not None:
                    yield cu, index
                cu, index, stack, cur = None, {}, [], None
                continue
            depth = (len(rest) - len(body) - 1) // 2
            body = body.rstrip("\n")
            if body == "NULL":
                cur = None
                continue
            off = int(line[:colon], 16)
            del stack[depth:]
            parent = stack[-1] if stack else None
            cur = Die(off, body, parent)
            index[off] = cur
            if parent is None:
                cu = cur
            else:
                parent.children.append(cur)
            stack.append(cur)
        elif cur is not None:
            s = line.strip()
            if s.startswith("DW_AT_"):
                tab = s.find("\t")
                if tab < 0 or not s.endswith(")"):
                    continue
                name = s[:tab]
                raw = s[tab + 1:]
                if raw.startswith("(") and raw.endswith(")"):
                    raw = raw[1:-1]
                val = parse_value(raw)
                if name == "DW_AT_name" and isinstance(val, str) and "\\" in val:
                    val = ESCAPE_RE.sub(r"\1", val)
                cur.attrs[name] = val
    if cu is not None:
        yield cu, index
    proc.wait()


# ---------------------------------------------------------------------------------------------------------------------
# Rendering types as C++ declarators

LEAF_TAGS = {"DW_TAG_base_type", "DW_TAG_structure_type", "DW_TAG_class_type", "DW_TAG_union_type",
             "DW_TAG_enumeration_type", "DW_TAG_typedef", "DW_TAG_unspecified_type"}
RECORD_TAGS = {"DW_TAG_structure_type", "DW_TAG_class_type", "DW_TAG_union_type"}
SCOPE_TAGS = RECORD_TAGS | {"DW_TAG_namespace"}
KEYWORD = {"DW_TAG_structure_type": "struct", "DW_TAG_class_type": "class", "DW_TAG_union_type": "union",
           "DW_TAG_enumeration_type": "enum"}


class Ctx:
    """Per-compile-unit helpers."""

    def __init__(self, cu, index, lang):
        self.cu, self.index, self.lang = cu, index, lang
        # While rendering a template instance generically: {"types": {die offset: param}, "args": {arg text: param}}
        self.subst = None
        # typedef struct { ... } Name: references to the anonymous struct are spelled with the typedef's name
        self.typedef_names = {}
        for die in index.values():
            if die.tag == "DW_TAG_typedef" and isinstance(die.get("DW_AT_type"), int):
                t = index.get(die.get("DW_AT_type"))
                if t is not None and t.tag in KEYWORD and t.get("DW_AT_name") is None:
                    old = self.typedef_names.get(t.off)
                    # the struct's own name is its namespace-scope typedef, not a member typedef like ReturnType
                    if old is None or (old.parent.tag in RECORD_TAGS and die.parent.tag not in RECORD_TAGS):
                        self.typedef_names[t.off] = die

    def subst_text(self, s):
        return subst_template_args(s, self.subst["args"]) if self.subst else s

    def size_of(self, t):
        """sizeof a type DIE, or None."""
        while t is not None and t.tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type"):
            t = self.ref(t)
        if t is None:
            return None
        if t.tag in ("DW_TAG_pointer_type", "DW_TAG_reference_type"):
            return 4
        if t.tag == "DW_TAG_array_type":
            n = 1
            for sub in t.children:
                if sub.tag == "DW_TAG_subrange_type":
                    c = sub.get("DW_AT_count")
                    if not isinstance(c, int):
                        return None
                    n *= c
            e = self.size_of(self.ref(t))
            return n * e if e is not None else None
        return t.get("DW_AT_byte_size")

    def is_const(self, t):
        while t is not None and t.tag in ("DW_TAG_typedef", "DW_TAG_array_type", "DW_TAG_volatile_type"):
            t = self.ref(t)
        return t is not None and t.tag == "DW_TAG_const_type"

    def is_safe_arg(self, t):
        """Whether a template argument's type can be told apart from unrelated uses (not int, float, ...)."""
        while t is not None and t.tag in ("DW_TAG_const_type", "DW_TAG_volatile_type"):
            t = self.ref(t)
        if t is None or t.tag == "DW_TAG_base_type":
            return False
        if t.tag == "DW_TAG_typedef":
            return self.is_safe_arg(self.ref(t))
        return True

    def ref(self, die, attr="DW_AT_type"):
        off = die.get(attr)
        return self.index.get(off) if isinstance(off, int) else None

    def qualname(self, die):
        parts = [die.get("DW_AT_name") or ""]
        p = die.parent
        while p is not None and p.tag in SCOPE_TAGS:
            n = p.get("DW_AT_name")
            if n is None:
                if p.tag == "DW_TAG_namespace":
                    n = "(anonymous namespace)"
                else:
                    n = "(anonymous)"
            if not (p.tag == "DW_TAG_namespace" and p.get("DW_AT_export_symbols")):  # inline namespace (__ndk1)
                parts.append(n)
            p = p.parent
        return "::".join(reversed(parts))

    def decl(self, t, inner="", deps=None, complete=True, cv=""):
        """C++ declaration of `inner` with type DIE `t`. Adds (qualname, needs_complete, die) to deps."""
        def j(*xs):
            return " ".join(x for x in xs if x)

        if t is None:
            return j(cv, "void", inner)
        if self.subst and t.off in self.subst["types"]:
            return j(cv, self.subst["types"][t.off], inner)
        tag = t.tag
        if tag in ("DW_TAG_const_type", "DW_TAG_volatile_type", "DW_TAG_restrict_type"):
            q = {"DW_TAG_const_type": "const", "DW_TAG_volatile_type": "volatile",
                 "DW_TAG_restrict_type": "__restrict"}[tag]
            return self.decl(self.ref(t), inner, deps, complete, j(cv, q) if q not in cv.split() else cv)
        if tag in ("DW_TAG_pointer_type", "DW_TAG_reference_type", "DW_TAG_rvalue_reference_type",
                   "DW_TAG_ptr_to_member_type"):
            target = self.ref(t)
            if tag == "DW_TAG_ptr_to_member_type":
                cls = self.ref(t, "DW_AT_containing_type")
                if deps is not None and cls is not None:
                    deps.append((self.qualname(cls), False, cls))
                if cls is None:
                    sym = "?::*"
                elif self.subst and cls.off in self.subst["types"]:
                    sym = self.subst["types"][cls.off] + "::*"
                else:
                    sym = self.subst_text(self.qualname(cls)) + "::*"
            else:
                sym = {"DW_TAG_pointer_type": "*", "DW_TAG_reference_type": "&",
                       "DW_TAG_rvalue_reference_type": "&&"}[tag]
            s = sym + (cv + " " if cv and tag != "DW_TAG_reference_type" else "") + inner
            s = s.rstrip()
            if target is not None and target.tag in ("DW_TAG_array_type", "DW_TAG_subroutine_type"):
                s = "(" + s + ")"
            return self.decl(target, s, deps, False)
        if tag == "DW_TAG_array_type":
            dims = ""
            for sub in t.children:
                if sub.tag == "DW_TAG_subrange_type":
                    n = sub.get("DW_AT_count")
                    if n is None and "DW_AT_upper_bound" in sub.attrs:
                        n = sub.get("DW_AT_upper_bound") + 1
                    if not isinstance(n, int):
                        dims += "[]"
                    elif self.subst:
                        dims += f"[{MARK}{n}{MARK}]"  # resolved to a parameter later, by comparing instances
                    else:
                        dims += f"[{n}]"
            return self.decl(self.ref(t), inner + dims, deps, complete, cv)
        if tag == "DW_TAG_subroutine_type":
            params = []
            for p in t.children:
                if p.tag == "DW_TAG_formal_parameter":
                    params.append(self.decl(self.ref(p), "", deps, False))
                elif p.tag == "DW_TAG_unspecified_parameters":
                    params.append("...")
            if not params and self.lang == "c++":
                plist = ""
            elif not params:
                plist = "void"
            else:
                plist = ", ".join(params)
            return self.decl(self.ref(t), f"{inner}({plist})", deps, False)
        # leaf
        name = self.leaf_name(t)
        if t.get("DW_AT_name") is None and t.off in self.typedef_names:
            t, tag = self.typedef_names[t.off], "DW_TAG_typedef"
        if deps is not None and tag != "DW_TAG_base_type" and tag != "DW_TAG_unspecified_type":
            deps.append((self.qualname(t), complete or tag in ("DW_TAG_typedef", "DW_TAG_enumeration_type"), t))
        return j(cv, name, inner)

    def leaf_name(self, t):
        if t.get("DW_AT_name") is None and t.tag in KEYWORD:
            if t.off in self.typedef_names:
                return self.subst_text(self.qualname(self.typedef_names[t.off]))
            return f"/* anonymous {KEYWORD[t.tag]} @{t.off:#x} */ int"
        name = self.subst_text(self.qualname(t))
        if self.lang == "c" and t.tag in KEYWORD:
            return KEYWORD[t.tag] + " " + name
        return name


# ---------------------------------------------------------------------------------------------------------------------
# Extraction into a CU-independent model
#
# Each declaration is a dict with "kind", "file" (output path), "line", "key" and kind-specific fields. Type
# references are pre-rendered: a declarator template with "{}" for the declared name, plus dependencies as
# (qualname, needs_complete).


def decl_loc(die):
    f = die.get("DW_AT_decl_file")
    if not isinstance(f, str):
        return None, None, 0
    p = norm_path(f)
    kind, out = classify(p)
    return kind, out if kind in ("project", "system") else p, die.get("DW_AT_decl_line", 0) or 0


def render(ctx, t, deps, complete=True):
    """Declarator template for type DIE t ("{}" marks where the name goes)."""
    d = []
    s = ctx.decl(t, "\x00", d, complete)
    deps.extend((q, c) for q, c, _ in d)
    return s.replace("\x00", "{}") if "\x00" in s else s + " {}"


def fmt(template, name):
    return template.replace("{}", name).strip()


ACCESS = {"DW_ACCESS_public": "public", "DW_ACCESS_protected": "protected", "DW_ACCESS_private": "private"}


class Extractor:
    def __init__(self):
        self.decls = {}  # key -> decl
        self.system_types = {}  # qualname -> include
        self.param_names = {}  # linkage name or key -> [names]
        self.declared = {}  # qualname -> keyword, for types only ever declared
        self.ctx = None

    # -- types ---------------------------------------------------------------------------------------------------------

    def record(self, die):
        ctx = self.ctx
        deps = []
        kind = KEYWORD[die.tag]
        bases, items = [], []
        member_types = {c.get("DW_AT_type") for c in die.children if c.tag in ("DW_TAG_member", "DW_TAG_typedef")}
        for c in die.children:
            line = c.get("DW_AT_decl_line", 0) or 0
            start, nitems = len(deps), len(items)
            if c.tag == "DW_TAG_inheritance":
                deps.append((ctx.qualname(ctx.ref(c)), True)) if ctx.ref(c) is not None else None
                bt = ctx.ref(c)
                bases.append({"name": (ctx.subst["types"][bt.off] if ctx.subst and bt is not None and bt.off in ctx.subst["types"]
                                       else ctx.subst_text(ctx.qualname(bt))) if bt is not None else "?",
                              "access": ACCESS.get(c.get("DW_AT_accessibility"),
                                                   "private" if kind == "class" else "public"),
                              "virtual": c.get("DW_AT_virtuality") is not None,
                              "offset": c.get("DW_AT_data_member_location")})
            elif c.tag == "DW_TAG_member":
                if c.get("DW_AT_artificial"):
                    continue  # _vptr$X: the compiler adds it again for the virtual functions
                t = ctx.ref(c)
                name = c.get("DW_AT_name") or ""
                static = bool(c.get("DW_AT_external") or c.get("DW_AT_declaration"))
                m = {"what": "field", "name": name, "line": line, "access": ACCESS.get(c.get("DW_AT_accessibility")),
                     "static": static,
                     "offset": c.get("DW_AT_data_member_location"), "bits": c.get("DW_AT_bit_size"),
                     "align": c.get("DW_AT_alignment")}
                if t is not None and t.tag in RECORD_TAGS | {"DW_TAG_enumeration_type"} and t.get("DW_AT_name") is None:
                    m["inline"] = self.type_body(t)  # anonymous struct/union member
                    m["type"] = "{}"
                    deps.extend(m["inline"]["deps"])
                else:
                    m["type"] = render(ctx, t, deps, not static)
                if m["static"] and c.get("DW_AT_const_value") is not None:
                    m["const_value"] = c.get("DW_AT_const_value")
                items.append(m)
            elif c.tag == "DW_TAG_subprogram":
                if c.get("DW_AT_artificial"):
                    continue
                m = self.method(c, die, deps)
                m["line"] = line
                items.append(m)
            elif c.tag in RECORD_TAGS | {"DW_TAG_enumeration_type", "DW_TAG_typedef"}:
                if c.get("DW_AT_name") is None and c.tag != "DW_TAG_typedef" and \
                        (c.tag != "DW_TAG_enumeration_type" or c.off in member_types or not c.children):
                    # anonymous nested types used by a member are emitted inline with that member (or as the
                    # typedef's); an anonymous enum nothing uses (enum { DOOR_TIME_... };) is a nested type
                    continue
                if c.get("DW_AT_declaration"):
                    items.append({"what": "fwd", "name": c.get("DW_AT_name"), "kw": KEYWORD.get(c.tag),
                                  "line": line, "access": ACCESS.get(c.get("DW_AT_accessibility"), "public")})
                    continue
                nested = self.type_decl(c)
                if nested is not None:
                    # clang doesn't record nested types' access, so it isn't known: make them public
                    items.append({"what": "nested", "decl": nested, "line": nested["line"] or line,
                                  "access": ACCESS.get(c.get("DW_AT_accessibility"), "public")})
                    deps.extend(nested["deps"])
            if len(items) > nitems:
                items[-1]["uses"] = {q for q, _ in deps[start:]}  # to emit nested types before their first use
        return {"bases": bases, "items": items, "deps": deps, "pack": self.layout(die)[0]}

    # -- alignment -----------------------------------------------------------------------------------------------------

    def align(self, t):
        """Natural alignment of a type DIE (AAPCS: 8-byte types are 8-aligned)."""
        if t is None:
            return 1
        memo = self.ctx.align_memo
        if t.off in memo:
            return memo[t.off]
        memo[t.off] = 1  # guards against recursion through incomplete types
        tag = t.tag
        a = t.get("DW_AT_alignment")
        if not a:
            if tag in ("DW_TAG_pointer_type", "DW_TAG_reference_type", "DW_TAG_rvalue_reference_type",
                       "DW_TAG_ptr_to_member_type"):
                a = 4
            elif tag in ("DW_TAG_base_type", "DW_TAG_enumeration_type"):
                a = min(t.get("DW_AT_byte_size") or 1, 8)
            elif tag in RECORD_TAGS:
                a = self.layout(t)[1]
            elif tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type", "DW_TAG_restrict_type",
                         "DW_TAG_array_type"):
                a = self.align(self.ctx.ref(t))
            else:
                a = 1
        memo[t.off] = a
        return a

    def layout(self, rec):
        """(pack, alignment) of a record: pack is the #pragma pack value that reproduces the DWARF offsets, or None."""
        memo = self.ctx.layout_memo
        if rec.off in memo:
            return memo[rec.off]
        memo[rec.off] = (None, 1)
        fields = []  # (offset, alignment)
        for c in rec.children:
            if c.tag in ("DW_TAG_member", "DW_TAG_inheritance") and isinstance(c.get("DW_AT_data_member_location"), int):
                if c.tag == "DW_TAG_member" and (c.get("DW_AT_external") or c.get("DW_AT_declaration")):
                    continue
                a = c.get("DW_AT_alignment") or self.align(self.ctx.ref(c))
                off = c.get("DW_AT_data_member_location")
                if c.get("DW_AT_bit_size"):
                    off = 0  # bitfields' storage units can straddle; don't infer packing from them
                fields.append((off, a))
        size = rec.get("DW_AT_byte_size") or 0
        natural = max([a for _, a in fields] + [1])
        result = (None, natural)
        if rec.get("DW_AT_declaration") or not fields:
            pass
        elif any(off % a for off, a in fields) or size % natural:
            for k in (4, 2, 1):
                if k < natural and all(off % min(a, k) == 0 for off, a in fields) and size % min(natural, k) == 0:
                    result = (k, min(natural, k))
                    break
        memo[rec.off] = result
        return result

    def generic_passes(self, die, d, body):
        """Render a template instance again with its arguments replaced by the parameters (see zip_generic)."""
        ctx = self.ctx
        targs = []
        for c in die.children:
            if c.tag == "DW_TAG_template_type_parameter":
                t = ctx.ref(c)
                offs = []
                while t is not None and t.tag == "DW_TAG_typedef" and t.parent is not None \
                        and ctx.qualname(t.parent) == ctx.qualname(die):
                    offs.append(t.off)  # CPool<TxdDef, TxdDef>'s argument is spelled as its own ReturnType
                    t = ctx.ref(t)
                targs.append({"name": c.get("DW_AT_name") or "T", "kind": "type", "arg": ctx.decl(t),
                              "safe": ctx.is_safe_arg(t), "size": ctx.size_of(t), "off": t.off if t else None,
                              "alias_offs": offs})
            elif c.tag == "DW_TAG_template_value_parameter":
                v = c.get("DW_AT_const_value")
                targs.append({"name": c.get("DW_AT_name") or "N", "kind": "value", "arg": str(v), "value": v})
        # spell the arguments as the instance's name does (CPool<TxdDef, TxdDef>, not an anonymous struct)
        spelled = split_template_args(d["qualname"]) if "<" in d["qualname"] else []
        if len(spelled) == len(targs):
            for a, sp in zip(targs, spelled):
                a["arg"] = sp
        d["targs"] = targs
        saved = ctx.subst
        bodies = {}
        for mode in ("all", "safe"):
            use = [a for a in targs if mode == "all" or a["kind"] == "value" or a["safe"]]
            types = {a["off"]: a["name"] for a in use if a["kind"] == "type" and a["off"] is not None}
            types.update({o: a["name"] for a in use if a["kind"] == "type" for o in a.get("alias_offs", ())})
            ctx.subst = {"types": types,
                         "args": {a["arg"]: a["name"] for a in use}}
            bodies[mode] = self.record(die)
        ctx.subst = saved
        zip_generic(body, bodies["all"], bodies["safe"])
        for b, ba in zip(d["bases"], body["bases"]):
            b["g"] = ba.get("g")

    def type_body(self, die):
        if die.tag == "DW_TAG_enumeration_type":
            return {"kw": "enum", "enum": self.enum_values(die), "deps": [], "size": die.get("DW_AT_byte_size")}
        body = self.record(die)
        body["kw"] = KEYWORD[die.tag]
        body["size"] = die.get("DW_AT_byte_size")
        return body

    def enum_values(self, die):
        return [(c.get("DW_AT_name"), c.get("DW_AT_const_value")) for c in die.children
                if c.tag == "DW_TAG_enumerator"]

    def method(self, c, cls, deps):
        ctx = self.ctx
        params, this_const, static = [], False, True
        variadic = False
        for p in c.children:
            if p.tag == "DW_TAG_formal_parameter":
                if p.get("DW_AT_artificial"):
                    static = False
                    t = ctx.ref(p)
                    while t is not None and t.tag == "DW_TAG_pointer_type":
                        t = ctx.ref(t)
                    if t is not None and t.tag == "DW_TAG_const_type":
                        this_const = True
                    continue
                params.append(render(ctx, ctx.ref(p), deps, False))
            elif p.tag == "DW_TAG_unspecified_parameters":
                variadic = True
        name = c.get("DW_AT_name") or ""
        clsname = cls.get("DW_AT_name") or ""
        base = clsname.split("<")[0]
        is_ctor = name == base
        is_dtor = name == "~" + base
        conversion = name.startswith("operator ") and name.split(" ", 1)[1] not in ("new", "delete", "new[]", "delete[]")
        ret = None if (is_ctor or is_dtor or conversion) else render(ctx, ctx.ref(c), deps, False)
        return {"what": "method", "name": name, "linkage": c.get("DW_AT_linkage_name"),
                "ret": ret, "params": params, "variadic": variadic, "const": this_const, "static": static,
                "virtual": c.get("DW_AT_virtuality"), "vindex": c.get("DW_AT_vtable_elem_location"),
                "explicit": bool(c.get("DW_AT_explicit")),
                "access": ACCESS.get(c.get("DW_AT_accessibility"))}

    def type_decl(self, die):
        """Model for a named type definition (record, enum, typedef) or None."""
        ctx = self.ctx
        kind_, file, line = decl_loc(die)
        if kind_ != "project":
            return None
        qn = ctx.qualname(die)
        if die.tag == "DW_TAG_enumeration_type" and die.get("DW_AT_name") is None:
            qn += anonymous_enum_tag(self.enum_values(die))  # enum { A, B }; keyed by its enumerators
        d = {"qualname": qn, "name": die.get("DW_AT_name"), "file": file, "line": line, "deps": [],
             "scope": self.scope_of(die)}
        if die.tag == "DW_TAG_typedef":
            t = ctx.ref(die)
            d["kind"] = "typedef"
            if t is not None and t.tag in RECORD_TAGS | {"DW_TAG_enumeration_type"} and t.get("DW_AT_name") is None \
                    and ctx.typedef_names.get(t.off, die) is die:  # not a second typedef of a typedef-named struct
                d["inline"] = self.type_body(t)  # typedef struct { ... } Name;
                d["type"] = "{}"
                d["line"] = min(line, t.get("DW_AT_decl_line") or line)
                d["deps"].extend(d["inline"]["deps"])
            elif t is not None and ctx.subst and t.off in ctx.subst["types"]:
                d["type"] = ctx.subst["types"][t.off] + " {}"
            elif t is not None and t.tag in RECORD_TAGS:
                # typedef struct X Y; the elaborated specifier also declares X, so X needn't be complete
                d["type"] = KEYWORD[t.tag] + " " + ctx.subst_text(ctx.qualname(t)) + " {}"
                if ctx.lang == "c++":  # in C (libpng, zlib) the struct's header often includes this one back
                    d["target"] = ctx.qualname(t)
                d["deps"].append((ctx.qualname(t), False))
            else:
                d["type"] = render(ctx, t, d["deps"], False)
                u = t
                while u is not None and u.tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type"):
                    u = ctx.ref(u)
                if u is not None and u.tag in RECORD_TAGS and u.get("DW_AT_name"):
                    d["target"] = ctx.qualname(u)  # typedef CVector CollisionVector
        elif die.tag == "DW_TAG_enumeration_type":
            d["kind"] = "enum"
            d["enum"] = self.enum_values(die)
            d["size"] = die.get("DW_AT_byte_size")
            if d["name"] is None:
                d["origin"] = f"{file}:{line}"
            ut = ctx.ref(die)
            d["underlying"] = ctx.decl(ut) if ut is not None and die.get("DW_AT_enum_class") else None
        else:
            d["kind"] = "record"
            d["kw"] = KEYWORD[die.tag]
            d["size"] = die.get("DW_AT_byte_size")
            d["template"] = any(c.tag in ("DW_TAG_template_type_parameter", "DW_TAG_template_value_parameter")
                                for c in die.children) or "<" in (d["name"] or "")
            d["tparams"] = []
            for c in die.children:
                if c.tag == "DW_TAG_template_type_parameter":
                    d["tparams"].append(("typename", c.get("DW_AT_name") or "T"))
                    render(ctx, ctx.ref(c), d["deps"], False)
                elif c.tag == "DW_TAG_template_value_parameter":
                    d["tparams"].append((ctx.decl(ctx.ref(c)), c.get("DW_AT_name") or "N"))
            body = self.record(die)
            d.update(bases=body["bases"], items=body["items"], pack=body["pack"])
            if d["tparams"] and d.get("scope") is not None:
                self.generic_passes(die, d, body)
            d["deps"].extend(body["deps"])
        d["key"] = ("type", qn, file.lower(), line)
        return d

    def scope_of(self, die):
        """Enclosing namespaces (outermost first); None if nested in a class."""
        ns = []
        p = die.parent
        while p is not None and p.tag != "DW_TAG_compile_unit":
            if p.tag != "DW_TAG_namespace":
                return None
            if not p.get("DW_AT_export_symbols"):
                ns.append(p.get("DW_AT_name") or "")
            p = p.parent
        return list(reversed(ns))

    # -- functions and variables ---------------------------------------------------------------------------------------

    def function(self, die, spec=None):
        ctx = self.ctx
        src = spec if spec is not None else die
        kind_, file, line = decl_loc(src)
        if kind_ != "project":
            return None
        deps = []
        params, names, variadic = [], [], False
        for p in src.children:
            if p.tag == "DW_TAG_formal_parameter":
                params.append(render(ctx, ctx.ref(p), deps, False))
                names.append(p.get("DW_AT_name"))
            elif p.tag == "DW_TAG_unspecified_parameters":
                variadic = True
        if spec is not None:
            names = [p.get("DW_AT_name") for p in die.children if p.tag == "DW_TAG_formal_parameter"]
        name = src.get("DW_AT_name")
        linkage = src.get("DW_AT_linkage_name") or die.get("DW_AT_linkage_name")
        external = bool(src.get("DW_AT_external"))
        lang = ctx.lang
        return {"kind": "function", "name": name, "qualname": ctx.qualname(src), "file": file, "line": line,
                "scope": self.scope_of(src), "ret": render(ctx, ctx.ref(src), deps, False), "params": params,
                "names": names, "variadic": variadic, "static": not external,
                "c_linkage": lang == "c" or (external and linkage is None and name != "main"),
                "lang": lang, "linkage": linkage, "noreturn": bool(src.get("DW_AT_noreturn")), "deps": deps,
                "prototyped": bool(src.get("DW_AT_prototyped")) or lang != "c",
                "key": ("func", linkage or ctx.qualname(src), file.lower(), line if not linkage else 0)}

    def variable(self, die):
        ctx = self.ctx
        kind_, file, line = decl_loc(die)
        if kind_ != "project":
            return None
        deps = []
        external = bool(die.get("DW_AT_external"))
        return {"kind": "variable", "name": die.get("DW_AT_name"), "qualname": ctx.qualname(die), "file": file,
                "line": line, "scope": self.scope_of(die),
                "type": render(ctx, ctx.ref(die), deps, not external),  # a static variable is a definition
                "align": die.get("DW_AT_alignment"), "const": ctx.is_const(ctx.ref(die)),
                "static": not external, "c_linkage": ctx.lang == "c" or (external and not die.get("DW_AT_linkage_name")),
                "lang": ctx.lang, "deps": deps, "key": ("var", ctx.qualname(die), file.lower(), line)}

    # -- per CU --------------------------------------------------------------------------------------------------------

    def add(self, d):
        if d is None:
            return
        old = self.decls.get(d["key"])
        if old is None:
            self.decls[d["key"]] = d
        else:
            merge(old, d)

    def system_type(self, die):
        kind_, path, _ = decl_loc(die)
        if kind_ == "system" and die.get("DW_AT_name") and not die.get("DW_AT_declaration"):
            self.system_types.setdefault(self.ctx.qualname(die), path)

    def walk(self, die):
        for c in die.children:
            tag = c.tag
            if tag in RECORD_TAGS or tag in ("DW_TAG_enumeration_type", "DW_TAG_typedef"):
                if (c.get("DW_AT_name") or "").startswith("__builtin_"):
                    continue  # typedefs the compiler predefines (__builtin_va_list)
                if c.get("DW_AT_declaration") and c.get("DW_AT_name") and tag in RECORD_TAGS:
                    self.declared.setdefault(self.ctx.qualname(c), KEYWORD[tag])
                if c.get("DW_AT_declaration"):
                    continue
                if c.get("DW_AT_name") is None and (tag != "DW_TAG_enumeration_type" or not c.children
                                                    or c.off in self.ctx.typedef_names):
                    continue  # anonymous: emitted with its typedef or the member using it; anonymous enums stay
                self.system_type(c)
                self.add(self.type_decl(c))
                if tag in RECORD_TAGS:
                    self.walk_members(c)
            elif tag == "DW_TAG_namespace":
                self.walk(c)
            elif tag == "DW_TAG_subprogram":
                spec = self.ctx.ref(c, "DW_AT_specification")
                origin = self.ctx.ref(c, "DW_AT_abstract_origin")
                if origin is not None:
                    spec = self.ctx.ref(origin, "DW_AT_specification") or origin
                    if spec is origin and origin.get("DW_AT_specification") is None:
                        # concrete out-of-line copy of an inline function: names come from the abstract instance
                        continue
                if spec is not None and spec.parent is not None and spec.parent.tag in RECORD_TAGS:
                    self.member_names(c, spec)
                    continue
                if c.get("DW_AT_artificial") or c.get("DW_AT_name") is None and spec is None:
                    continue
                if not is_identifier((spec or c).get("DW_AT_name")):
                    continue  # __cxx_global_array_dtor.42 and the like
                self.add(self.function(c, spec))
            elif tag == "DW_TAG_variable":
                spec = self.ctx.ref(c, "DW_AT_specification")
                if spec is not None or not is_identifier(c.get("DW_AT_name")):
                    continue  # static data member definition, anonymous or compiler-generated
                if c.get("DW_AT_location") is None and not c.get("DW_AT_declaration") and not c.get("DW_AT_external"):
                    continue
                self.add(self.variable(c))

    def walk_members(self, rec):
        for c in rec.children:
            if c.tag in RECORD_TAGS and c.get("DW_AT_name") and not c.get("DW_AT_declaration"):
                self.walk_members(c)

    def member_names(self, definition, spec):
        link = spec.get("DW_AT_linkage_name") or definition.get("DW_AT_linkage_name")
        if not link:
            return
        names = [p.get("DW_AT_name") for p in definition.children
                 if p.tag == "DW_TAG_formal_parameter" and not p.get("DW_AT_artificial")]
        if any(names) and link not in self.param_names:
            self.param_names[link] = names

    def process(self, cu, index):
        lang = cu.get("DW_AT_language", "")
        lang = "c++" if "plus" in lang else "c" if "DW_LANG_C" in lang else "asm"
        if lang == "asm":
            return
        self.ctx = Ctx(cu, index, lang)
        self.ctx.align_memo, self.ctx.layout_memo = {}, {}
        self.walk(cu)
        self.ctx = None


def item_key(i):
    if i["what"] == "nested":
        return ("nested", i["decl"]["qualname"])
    return (i["what"], i.get("linkage") or i.get("name"), tuple(i.get("params", ())))


def merge(old, new):
    """Fold a second copy of a declaration into the first (other CUs may know different methods or names)."""
    if old["kind"] == "record":
        if not old.get("items") and new.get("items"):
            old.update(bases=new["bases"], items=new["items"], deps=new["deps"])
            return
        have = {item_key(i) for i in old["items"]}
        fields_old = [i for i in old["items"] if i["what"] == "field"]
        fields_new = [i for i in new["items"] if i["what"] == "field"]
        if [(f["name"], f["offset"]) for f in fields_old] != [(f["name"], f["offset"]) for f in fields_new]:
            old.setdefault("conflicts", 0)
            old["conflicts"] += 1
        added = False
        for i in new["items"]:
            k = item_key(i)
            if i["what"] in ("method", "nested", "fwd") and k not in have:
                old["items"].append(i)
                have.add(k)
                added = True
        if added:
            # a type only forward-declared in one CU may be defined in another
            defined = {i["decl"]["name"] for i in old["items"] if i["what"] == "nested"}
            old["items"] = [i for i in old["items"] if not (i["what"] == "fwd" and i["name"] in defined)]
            old["items"].sort(key=lambda i: i["line"])
            old["deps"] = old["deps"] + new["deps"]
    elif old["kind"] == "function":
        if not any(old["names"]) and any(new["names"]):
            old["names"] = new["names"]


# ---------------------------------------------------------------------------------------------------------------------
# Template definitions, reconstructed by comparing a template's instances
#
# Each instance was rendered three ways (zip_generic): concrete, with every parameter substituted ("all"), and with
# only the parameters whose arguments can't be confused with unrelated types substituted ("safe"). A member whose
# concrete type differs between instances depends on the parameters, so it takes the "all" rendering; otherwise the
# "safe" one. Array sizes are resolved to a value parameter, or to sizeof(T) when that holds for every instance.


class NotGeneric(Exception):
    pass


def size_candidates(n, targs, varies):
    out = [a["name"] for a in targs if a["kind"] == "value" and a.get("value") == n]
    if varies:  # sizeof only when instances disagree; one instance can't tell sizeof(T) from a coincidence
        out += [f"sizeof({a['name']})" for a in targs if a["kind"] == "type" and a.get("size") == n]
    return out


def resolve_marks(versions):
    """versions: [(generic text with size marks, targs)]. The single text they agree on, or raise NotGeneric."""
    marks = [MARK_RE.findall(g) for g, _ in versions]
    if len({len(m) for m in marks}) != 1:
        raise NotGeneric("array dimensions differ")
    chosen = []
    for k in range(len(marks[0])):
        vals = [int(m[k]) for m in marks]
        varies = len(set(vals)) > 1
        common = None
        for (_, targs), v in zip(versions, vals):
            c = size_candidates(v, targs, varies)
            common = c if common is None else [x for x in common if x in c]
        if common:
            chosen.append(common[0])
        elif not varies:
            chosen.append(str(vals[0]))
        else:
            raise NotGeneric(f"array size {vals} matches no parameter")
    texts = []
    for g, targs in versions:
        it = iter(chosen)
        texts.append((MARK_RE.sub(lambda m: next(it), g), targs))
    if len({t for t, _ in texts}) != 1:
        # CPool<CPed, CPed>: with T and S the same type, which parameter a use belongs to is ambiguous; trust the
        # instances whose type arguments are all different
        distinct = {t for t, targs in texts
                    if len({a["arg"] for a in targs if a["kind"] == "type"}) == sum(a["kind"] == "type" for a in targs)}
        if len(distinct) == 1:
            return distinct.pop()
        raise NotGeneric(f"instances disagree: {sorted({t for t, _ in texts})}")
    return texts[0][0]


def all_safe(targs):
    """Whether every type argument of an instance can be told apart: none int-like, no two the same."""
    types = [a for a in targs if a["kind"] == "type"]
    return all(a["safe"] for a in types) and len({a["arg"] for a in types}) == len(types)


def pick(versions):
    """versions: [(concrete, generic_all, generic_safe, targs)] for one type across the instances that have it.

    If the concrete types differ, the use depends on the parameters. If not, instances whose arguments can't be
    mistaken for other types (all_safe) say whether a use is a parameter; only without any does the substitution
    of an int-like argument have to be taken on trust.
    """
    if len({c for c, _, _, _ in versions}) > 1:
        return resolve_marks([(ga, t) for _, ga, _, t in versions])
    safe = [v for v in versions if all_safe(v[3])] or versions
    try:
        return resolve_marks([(ga, t) for _, ga, _, t in safe])
    except NotGeneric:
        return versions[0][0]


def generic_item_key(i):
    w = i["what"]
    if w == "method":
        (ret, params), _ = i["g"]
        return ("method", i["name"], i["const"], i["static"], MARK_RE.sub("", ret or ""),
                tuple(MARK_RE.sub("", p) for p in params))
    if w == "nested":
        return ("nested", i["decl"]["name"])
    return (w, i.get("name"))


def normalise(text):
    return " ".join(re.sub(r"([*&(),\[\]<>])", r" \1 ", text).split())


def instantiate(text, targs):
    """A resolved generic type with an instance's arguments put back, for comparing with its concrete type."""
    for a in targs:
        if a["kind"] == "type" and a.get("size") is not None:
            text = text.replace(f"sizeof({a['name']})", str(a["size"]))
        text = re.sub(rf"\b{re.escape(a['name'])}\b", a["arg"], text)
    return normalise(text)


def generic_body(bodies, param_names, self_base=""):
    """bodies: [(body with zipped generic renderings, targs)] -> a body with resolved types.

    The definition is built from the instances whose arguments can't be confused with other types. The others only
    add members it doesn't explain (instantiated with their arguments, it must give their concrete types)."""
    safe = [(b, t) for b, t in bodies if all_safe(t)]
    if not safe or len(safe) == len(bodies):
        return generic_body_of(bodies, param_names)
    fields = [[i.get("name") for i in b.get("items", ()) if i["what"] == "field"] for b, _ in bodies]
    if any(f != fields[0] for f in fields):
        raise NotGeneric("data members differ")
    out = generic_body_of(safe, param_names)
    for b, t in bodies:
        if all_safe(t):
            continue
        for u in b.get("items", ()):
            if u["what"] != "method":
                continue
            try:  # this instance's own generic rendering, put back to concrete with its arguments
                (ret_a, params_a) = u["g"][0]
                sig = [instantiate(strip_self(resolve_marks([(ret_a or "", t)]), self_base), t)] + \
                    [instantiate(strip_self(resolve_marks([(p, t)]), self_base), t) for p in params_a]
            except NotGeneric:
                sig = None
            covered = any(i["what"] == "method" and i["name"] == u["name"] and i["const"] == u["const"]
                          and len(i["params"]) == len(u["params"])
                          and [instantiate(strip_self(i["ret"] or "", self_base), t)] +
                          [instantiate(strip_self(p, self_base), t) for p in i["params"]] == sig
                          for i in out["items"])
            if not covered:  # a member only this instance shows: no evidence of what's a parameter
                item = dict(u)
                (ret_s, params_s) = u["g"][1]
                item["ret"] = resolve_marks([(ret_s, t)]) if u["ret"] is not None else None
                item["params"] = [resolve_marks([(p, t)]) for p in params_s]
                out["items"].append(item)
    out["items"] = dedupe_items(out["items"])
    return out


def dedupe_items(items):
    seen, unique = set(), []
    for i in items:
        if i["what"] == "method":
            k = ("method", i["name"], i["const"], i["static"], tuple(i["params"]))
        elif i["what"] == "nested":
            k = ("nested", i["decl"]["name"])
        else:
            k = (i["what"], i.get("name"))
        if k not in seen:
            seen.add(k)
            unique.append(i)
    unique.sort(key=lambda i: i["line"])
    return unique


def generic_body_of(bodies, param_names):
    first = bodies[0][0]
    out = {"kw": first.get("kw"), "size": None, "pack": first.get("pack")}
    if any(b.get("pack") != first.get("pack") for b, _ in bodies):
        raise NotGeneric("packing differs")
    nb = {len(b.get("bases", ())) for b, _ in bodies}
    if len(nb) != 1:
        raise NotGeneric("bases differ")
    out["bases"] = []
    for k, base in enumerate(first.get("bases", ())):
        vs = [(b["bases"][k]["name"], *b["bases"][k]["g"], t) for b, t in bodies]
        out["bases"].append(dict(base, name=pick(vs)))
    groups, order = {}, []
    for b, t in bodies:
        for i in b.get("items", ()):
            k = generic_item_key(i)
            if k not in groups:
                groups[k] = []
                order.append(k)
            groups[k].append((i, t))
    fields = [[i.get("name") for i in b.get("items", ()) if i["what"] == "field"] for b, _ in bodies]
    if any(f != fields[0] for f in fields):
        raise NotGeneric("data members differ")
    items = []
    for k in order:
        group = groups[k]
        i0 = group[0][0]
        w = i0["what"]
        item = dict(i0)
        if w == "field":
            if "inline" in i0:
                item["inline"] = generic_body([(i["inline"], t) for i, t in group], param_names)
            else:
                item["type"] = pick([(i["type"], *i["g"], t) for i, t in group])
            if len({i["offset"] for i, _ in group}) > 1:
                item["offset"] = None
        elif w == "method":
            if i0["ret"] is not None:
                item["ret"] = pick([(i["ret"], i["g"][0][0], i["g"][1][0], t) for i, t in group])
            item["params"] = [pick([(i["params"][n], i["g"][0][1][n], i["g"][1][1][n], t) for i, t in group])
                              for n in range(len(i0["params"]))]
            for i, _ in group:
                names = param_names.get(i["linkage"]) if i["linkage"] else None
                if names and any(names):
                    item["pnames"] = names
                    break
        elif w == "nested":
            d0 = i0["decl"]
            nd = dict(d0)
            if d0["kind"] == "record":
                nd.update(generic_body([(i["decl"], t) for i, t in group], param_names))
                nd["size"] = None
            elif d0["kind"] == "typedef":
                plain = [(i, t) for i, t in group if "inline" not in i["decl"] and "g" in i["decl"]]
                if plain:  # typedef T Name; where some instances' T was an anonymous struct
                    nd.pop("inline", None)
                    nd["type"] = pick([(i["decl"]["type"], *i["decl"]["g"], t) for i, t in plain])
                elif all("inline" in i["decl"] for i, _ in group):
                    nd["inline"] = generic_body([(i["decl"]["inline"], t) for i, t in group], param_names)
                else:
                    raise NotGeneric(f"nested typedef {d0['name']} can't be compared")
            item["decl"] = nd
        items.append(item)
    out["items"] = dedupe_items(items)
    return out


def strip_self(text, base):
    """'CPool<anything>::ReturnType' inside CPool's own definition is just 'ReturnType'."""
    out, i = [], 0
    while True:
        k = text.find(base + "<", i)
        if k < 0 or (k > 0 and (text[k - 1].isalnum() or text[k - 1] in "_:")):
            if k < 0:
                out.append(text[i:])
                return "".join(out)
            out.append(text[i:k + 1])
            i = k + 1
            continue
        depth, j = 0, k + len(base)
        while j < len(text):
            depth += {"<": 1, ">": -1}.get(text[j], 0)
            j += 1
            if depth == 0:
                break
        if text.startswith("::", j):
            out.append(text[i:k])
            i = j + 2
        else:
            out.append(text[i:j])
            i = j


def tidy_dependent_names(body, self_id, params):
    """Inside the template, 'CPool<T, S>::StorageType' is just 'StorageType'; other dependent qualified names need
    'typename'."""
    dep = re.compile(r"(?<![\w:])((?:const )?)([A-Za-z_]\w*<[^;{}]*?\b(?:" + "|".join(map(re.escape, params)) +
                     r")\b[^;{}]*?>::\w+)")

    base = self_id.split("<")[0]

    def fix(text):
        if text is None:
            return None
        text = strip_self(text, base)
        return dep.sub(lambda m: m.group(1) + "typename " + m.group(2), text)

    for b in body.get("bases", ()):
        b["name"] = fix(b["name"])
    for i in body.get("items", ()):
        if i["what"] == "field":
            if "inline" in i:
                tidy_dependent_names(i["inline"], self_id, params)
            else:
                i["type"] = fix(i["type"])
        elif i["what"] == "method":
            i["ret"] = fix(i["ret"])
            i["params"] = [fix(p) for p in i["params"]]
        elif i["what"] == "nested":
            d = i["decl"]
            if d["kind"] == "record":
                tidy_dependent_names(d, self_id, params)
            elif "inline" in d:
                tidy_dependent_names(d["inline"], self_id, params)
            elif "type" in d:
                d["type"] = fix(d["type"])


def body_text(body):
    """Every type spelled in a resolved body, for working out what it depends on."""
    parts = [b["name"] for b in body.get("bases", ())]
    for i in body.get("items", ()):
        if i["what"] == "field":
            parts.append(body_text(i["inline"]) if "inline" in i else i["type"])
        elif i["what"] == "method":
            parts += [i["ret"] or ""] + list(i["params"])
        elif i["what"] == "nested":
            d = i["decl"]
            parts.append(body_text(d) if d["kind"] == "record" else
                         body_text(d["inline"]) if "inline" in d else d.get("type", ""))
    return " ".join(parts)


def build_generic(insts, param_names, sizes):
    """A template definition from its instances, or raise NotGeneric. sizes: qualname -> sizeof, for arguments the
    instance's compile unit only declared."""
    for d in insts:
        for a in d["targs"]:
            if a["kind"] == "type" and a.get("size") is None:
                a["size"] = sizes.get(re.sub(r"\b(const|volatile)\b", "", a["arg"]).strip())
    first = insts[0]
    if any(d["tparams"] != first["tparams"] for d in insts):
        raise NotGeneric("parameter lists differ")
    body = generic_body([(d, d["targs"]) for d in insts], param_names, first["name"].split("<")[0])
    base = first["name"].split("<")[0]
    plist = ", ".join(f"{k} {n}" for k, n in first["tparams"])
    g = {"kind": "record", "kw": first["kw"], "name": base, "qualname": first["qualname"].split("<")[0],
         "file": first["file"], "line": min(d["line"] for d in insts), "scope": first["scope"],
         "template_head": f"template <{plist}>", "instances": [d["qualname"] for d in insts]}
    g.update(body)
    names = [n for _, n in first["tparams"]]
    tidy_dependent_names(g, f"{base}<{', '.join(names)}>", names)
    g["items"] = dedupe_items(g["items"])
    # dependencies: what the instances use that the definition still spells out (not the arguments); template-ids
    # only need their template
    text = body_text(g)
    words = set(re.findall(r"[A-Za-z_][\w:]*", text))
    deps = []
    for d in insts:
        for q, c in d["deps"]:
            name = q.split("<")[0]
            if name == base or name not in words:
                continue
            deps.append((q, c) if "<" not in q else (q, False))
    g["deps"] = list(dict.fromkeys(deps))
    return g


# ---------------------------------------------------------------------------------------------------------------------
# Emitting


MARK = "\x01"
MARK_RE = re.compile(MARK + r"(\d+)" + MARK)


def subst_template_args(s, amap):
    """Replace template arguments equal to a key of amap, in every template-id in s."""
    if "<" not in s or not amap:
        return s
    out, i = [], 0
    while i < len(s):
        ch = s[i]
        if ch == "<" and i > 0 and (s[i - 1].isalnum() or s[i - 1] == "_"):
            depth, j = 1, i + 1
            while j < len(s) and depth:
                depth += {"<": 1, ">": -1}.get(s[j], 0)
                j += 1
            args = split_template_args("x" + s[i:j])
            args = [amap.get(a, subst_template_args(a, amap)) for a in args]
            out.append("<" + ", ".join(args) + ">")
            i = j
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def zip_generic(c, a, s):
    """Attach the generic renderings (all parameters substituted, safe ones only) of a body to its concrete items."""
    for b, ba, bs in zip(c.get("bases", ()), a.get("bases", ()), s.get("bases", ())):
        b["g"] = (ba["name"], bs["name"])
    for i, ia, is_ in zip(c.get("items", ()), a.get("items", ()), s.get("items", ())):
        w = i["what"]
        if w == "field":
            if "inline" in i:
                zip_generic(i["inline"], ia["inline"], is_["inline"])
            else:
                i["g"] = (ia["type"], is_["type"])
        elif w == "method":
            i["g"] = ((ia["ret"], tuple(ia["params"])), (is_["ret"], tuple(is_["params"])))
        elif w == "nested":
            dc, da, ds = i["decl"], ia["decl"], is_["decl"]
            if dc["kind"] == "record":
                zip_generic(dc, da, ds)
            elif dc["kind"] == "typedef":
                if "inline" in dc:
                    zip_generic(dc["inline"], da["inline"], ds["inline"])
                else:
                    dc["g"] = (da["type"], ds["type"])


def hoist_nested(items):
    """Move each nested type definition before the first member that uses it (DWARF lines can put it after)."""
    items = list(items)
    for i in [i for i in items if i["what"] == "nested"]:
        q = i["decl"]["qualname"]
        k = items.index(i)
        for j in range(k):
            if any(u == q or u.startswith(q + "::") or ("<" in u and q in u) for u in items[j].get("uses", ())):
                items.insert(j, items.pop(k))
                break
    return items


def drop_shadowed_enums(decls):
    """The decls without the anonymous enums that are another enum's copy: a CU that only uses the enumerators of
    typedef enum { ... } Name, or of a member's enum { ... } m_x, has the enum without the typedef or the member."""
    named = set()

    def collect(d):
        if d["kind"] == "enum" and d["name"]:
            named.add(tuple(n for n, _ in d["enum"]))
        if d.get("inline", {}).get("kw") == "enum":
            named.add(tuple(n for n, _ in d["inline"]["enum"]))
        for i in d.get("items", ()):
            if i.get("inline", {}).get("kw") == "enum":
                named.add(tuple(n for n, _ in i["inline"]["enum"]))
            if i["what"] == "nested":
                collect(i["decl"])

    def shadowed(d):
        return d["kind"] == "enum" and not d["name"] and tuple(n for n, _ in d["enum"]) in named

    def prune(d):
        if d.get("items") and any(i["what"] == "nested" and shadowed(i["decl"]) for i in d["items"]):
            d = dict(d, items=[i for i in d["items"] if not (i["what"] == "nested" and shadowed(i["decl"]))])
        if d.get("items"):
            d["items"] = [dict(i, decl=prune(i["decl"])) if i["what"] == "nested" else i for i in d["items"]]
        return d

    for d in decls.values():
        collect(d)
    return {k: prune(d) for k, d in decls.items() if not shadowed(d)}


def anonymous_enum_tag(values):
    """Qualified-name stand-in for an anonymous enum, unique by its first enumerator."""
    return f"(anonymous enum {values[0][0] if values else ''})"


def is_identifier(name):
    return isinstance(name, str) and (re.fullmatch(r"[A-Za-z_]\w*", name) is not None or name.startswith("operator"))


def primaries_path(home):
    """Primary template declarations get their own header, so instances needn't include the template's header."""
    return f"{home}.inst/templates.h"


def instance_path(home, qualname):
    """Each template instance gets its own header next to the template's, to avoid include cycles."""
    name = re.sub(r"[^A-Za-z0-9]+", "_", qualname).strip("_")
    return f"{home}.inst/{name}.h"


BUILTIN_WORDS = {"const", "volatile", "unsigned", "signed", "char", "short", "int", "long", "float", "double", "bool",
                 "void", "wchar_t", "true", "false"}


def template_arg_deps(q, complete):
    """(name, needs_complete) for the types named in a template-id's arguments."""
    out = []
    for a in split_template_args(q):
        by_value = not a.rstrip().endswith(("*", "&"))
        name = re.sub(r"\b(const|volatile)\b|[*&]", " ", a).strip()
        if not name or re.fullmatch(r"-?[\d.]+[uUlLfF]*", name) or all(w in BUILTIN_WORDS for w in name.split()):
            continue
        if "(" in name:
            continue  # function types
        out.append((name, complete and by_value))
        if "<" in name:
            out += template_arg_deps(name, complete and by_value)
    return out


def split_template_args(q):
    """Top-level template arguments of 'Name<a, b<c, d>>'."""
    inner = q[q.index("<") + 1:q.rindex(">")]
    args, depth, cur = [], 0, ""
    for ch in inner:
        if ch == "<" or ch == "(":
            depth += 1
        elif ch == ">" or ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            args.append(cur.strip())
            cur = ""
        else:
            cur += ch
    args.append(cur.strip())
    return args


class Emitter:
    def __init__(self, model):
        self.decls = drop_shadowed_enums(model["decls"])
        self.system_types = model["system_types"]
        self.param_names = model["param_names"]
        self.declared = model["declared"]
        self.by_file = collections.defaultdict(list)
        self.defs = collections.defaultdict(list)  # qualname -> [decl]
        # The original paths are Windows paths, so case variants are the same file: use the most common spelling
        spellings = collections.defaultdict(collections.Counter)
        for d in self.decls.values():
            if not d.get("origin"):
                spellings[d["file"].lower()][d["file"]] += 1
        voted = set(spellings)
        for d in self.decls.values():  # anonymous enums only vote for files nothing else is in (keeps names stable)
            if d.get("origin") and d["file"].lower() not in voted:
                spellings[d["file"].lower()][d["file"]] += 1
        canonical = {low: c.most_common(1)[0][0] for low, c in spellings.items()}
        for d in self.decls.values():
            d["file"] = canonical[d["file"].lower()]
        # template definitions rebuilt from their instances; families that can't be fall back to specializations
        families = collections.defaultdict(list)
        for d in self.decls.values():
            if d["kind"] == "record" and d.get("template") and d.get("tparams") and d.get("scope") is not None \
                    and "targs" in d:
                families[(d["file"], d["qualname"].split("<")[0])].append(d)
        self.generics, self.generic_failures = [], {}
        sizes = {d["qualname"]: d["size"] for d in self.decls.values() if d["kind"] == "record" and d.get("size")}
        for (home, base), insts in sorted(families.items()):
            insts.sort(key=lambda d: d["qualname"])
            try:
                g = build_generic(insts, self.param_names, sizes)
            except NotGeneric as e:
                self.generic_failures[base] = str(e)
                continue
            self.generics.append((g, insts))
            self.by_file[home].append(g)
            self.defs[base].append({"kind": "template", "file": home, "qualname": base})
            for d in insts:
                d["generic_ok"] = True
                self.defs[d["qualname"]].append({"kind": "template", "file": home, "qualname": d["qualname"]})
                self.collect_nested(dict(d, file=home))
        self.primaries = collections.defaultdict(dict)  # template header -> {template name: declaration}
        for d in self.decls.values():
            if d.get("generic_ok"):
                continue
            if d["kind"] == "record" and d.get("template") and d.get("scope") is not None:
                base = d["qualname"].split("<")[0]
                home = d["file"]
                prim = primaries_path(home)
                if base not in self.primaries[prim]:
                    if d["tparams"]:
                        plist = ", ".join(f"{k} {n}" for k, n in d["tparams"])
                        decl = self.wrap_scope(d, f"template <{plist}> {d['kw']} {d['name'].split('<')[0]};")
                    else:
                        decl = f"// {base}: template parameters not in the DWARF"
                    self.primaries[prim][base] = decl
                    self.defs[base].append({"kind": "template", "file": prim, "qualname": base})
                    self.by_file.setdefault(prim, [])
                if d["tparams"]:
                    d["home"] = home
                    d["file"] = instance_path(home, d["qualname"])
                    d["deps"] = d["deps"] + [(base, False)]
        for d in self.decls.values():
            if d["kind"] == "record" and d.get("template") and (not d.get("tparams") or d.get("generic_ok")):
                continue
            self.by_file[d["file"]].append(d)
            if d["kind"] in ("record", "enum", "typedef"):
                self.defs[d["qualname"]].append(d)
            self.collect_nested(d)
        self.template_bases = {q for q, ds in self.defs.items() if ds[0]["kind"] == "template"}

    def collect_nested(self, d):
        for i in d.get("items", ()):
            if i["what"] == "nested":
                self.defs[i["decl"]["qualname"]].append(dict(i["decl"], file=d["file"], nested_in=d["qualname"]))
                self.collect_nested(i["decl"])

    def owner_file(self, qualname, prefer):
        """Header that defines qualname, or ('system', include) or None."""
        cands = self.defs.get(qualname)
        if cands:
            for c in cands:
                if c["file"] == prefer:
                    return c["file"]
            for c in cands:
                if posixpath.dirname(c["file"]) == posixpath.dirname(prefer):
                    return c["file"]
            return cands[0]["file"]
        if qualname in self.system_types:
            return ("system", self.system_types[qualname])
        outer = qualname.rsplit("::", 1)[0] if "::" in qualname else None
        if outer:
            return self.owner_file(outer, prefer)
        return None

    # -- one header ----------------------------------------------------------------------------------------------------

    def header(self, path):
        decls = sorted(self.by_file[path], key=lambda d: (d["line"], d["kind"]))
        includes, sys_includes, fwds, missing = set(), set(), {}, set()
        defined_here = set()
        for d in decls:
            if d["kind"] in ("record", "enum", "typedef"):
                defined_here.add(d["qualname"])
        for d in decls:
            deps = list(d["deps"])
            for q, complete in d["deps"]:
                if "<" in q and not d.get("template_head"):  # a template definition doesn't need its arguments
                    deps += template_arg_deps(q, complete)
            for q, complete in deps:
                target = next((c.get("target") for c in self.defs.get(q, ()) if c["kind"] == "typedef"), None) \
                    if complete else None
                if target:  # a typedef used by value needs the struct behind it (typedef struct X X, too)
                    rec = next((c for c in self.defs.get(target, ()) if c["kind"] == "record"), None)
                    if rec is not None and rec["file"] != path and not rec.get("nested_in"):
                        includes.add(rec["file"])
                if q.startswith("(") or "(anonymous" in q or q in ("void", "bool", "int"):
                    continue
                if q in defined_here:
                    if not complete and self.is_record(q):
                        fwds[q] = self.defs[q][0]  # C-style: struct X *next; before X is defined
                    continue
                own = self.owner_file(q, path)
                cand = self.defs[q][0] if self.defs.get(q) else None
                if own is None and "<" in q and q.split("<")[0] in self.template_bases and not complete:
                    home = self.defs[q.split("<")[0]][0]["file"]
                    if home != path:
                        includes.add(home)  # an instance nobody defines, of a known template
                elif own is None:
                    missing.add(q)
                    if not complete and q in self.declared and "::" not in q:
                        fwds[q] = {"kind": "record", "kw": self.declared[q]}
                elif isinstance(own, tuple):
                    sys_includes.add(own[1])
                elif cand is not None and cand.get("template") and cand["kind"] == "record" and not complete:
                    if primaries_path(cand["home"]) != path:
                        includes.add(primaries_path(cand["home"]))  # the primary template declaration is enough
                elif own == path:
                    if not complete and self.is_record(q):
                        fwds[q] = cand  # C-style self-references: struct X *next; before X is complete
                    continue
                elif complete or not self.is_record(q) or "::" in q:
                    includes.add(own)  # nested types can't be forward-declared
                else:
                    fwds[q] = cand
        body = [self.emit(d) for d in decls]
        primaries = dict(self.primaries.get(path, {}))  # emitted before everything else
        # templates used here but never defined anywhere: guess the parameter kinds from one instance
        for q in sorted(missing):
            if "<" in q and "::" not in q.split("<")[0]:
                base = q.split("<")[0]
                if base not in primaries and base not in self.template_bases:
                    args = split_template_args(q)
                    plist = ", ".join(f"int N{i}" if re.fullmatch(r"-?\d+[uUlL]*|true|false", a) else f"typename T{i}"
                                      for i, a in enumerate(args))
                    primaries[base] = f"template <{plist}> class {base};  // not defined in the DWARF; guessed"
        out = [f"// Generated by tools/dwarf2h.py from the DWARF in libGTASA.so. Original file: {path}", "#pragma once", ""]
        # before the includes: instance headers include this one back, and need the primary declared
        if primaries:
            out += list(primaries.values()) + [""]
        if any(inc.startswith(("asm/", "asm-generic/", "linux/", "bits/")) for inc in sys_includes):
            out.append("#include <stddef.h>")  # the NDK's internal headers expect size_t already
            sys_includes.discard("stddef.h")
        for inc in sorted(sys_includes):
            out.append(f"#include <{inc}>")
        for inc in sorted(includes):
            out.append(f'#include "{self.relpath(path, inc)}"')
        if sys_includes or includes:
            out.append("")
        fwd_lines = []
        for q, d in sorted(fwds.items()):
            if "::" in q or "<" in q or d.get("template") or d.get("nested_in"):
                continue
            if d["kind"] == "record":
                fwd_lines.append(f"{d['kw']} {q};")
        if fwd_lines:
            out += fwd_lines + [""]
        if missing:
            out.append("// Types used here whose definition isn't in the DWARF: " + ", ".join(sorted(missing)))
            out.append("")
        for b in body:
            if b:
                out += [b, ""]
        return "\n".join(out).rstrip() + "\n"

    def is_record(self, q):
        cands = self.defs.get(q)
        return bool(cands) and cands[0]["kind"] == "record"

    @staticmethod
    def relpath(frm, to):
        return posixpath.relpath(to, posixpath.dirname(frm))

    # -- declarations --------------------------------------------------------------------------------------------------

    def emit(self, d, indent=""):
        k = d["kind"]
        s = None
        if k == "record":
            s = self.emit_record(d, indent)
        elif k == "enum":
            s = self.emit_enum(d["name"], d["enum"], d.get("underlying"), indent) + ";"
            if d.get("origin"):  # enum { ... }; with no name: say where it comes from
                s = f"{indent}// anonymous enum, {d['origin']}\n{s}"
        elif k == "typedef":
            if "inline" in d:
                s = indent + "typedef " + self.emit_body(d["inline"], None, indent) + " " + d["name"] + ";"
                if d["inline"].get("pack"):
                    s = f"#pragma pack(push, {d['inline']['pack']})\n{s}\n#pragma pack(pop)"
            else:
                s = indent + "typedef " + fmt(d["type"], d["name"]) + ";"
        elif k == "function":
            s = indent + self.emit_function(d)
        elif k == "variable":
            pre = "static " if d["static"] else "extern "
            if d["c_linkage"] and d["lang"] == "c++":
                pre = 'extern "C" '
            if d["static"] and d["lang"] == "c++":
                pre = "// static "  # a definition local to its source file (and a const one needs its value)
            s = indent + pre + fmt(d["type"], d["name"]) + \
                (f" __attribute__((aligned({d['align']})))" if d.get("align") else "") + ";"
        return self.wrap_scope(d, s) if s else s

    @staticmethod
    def wrap_scope(d, s):
        ns = d.get("scope") or []
        if not ns:
            return s
        return "".join(f"namespace {n} {{ " if n else "namespace { " for n in ns) + s.strip() + " }" * len(ns)

    def emit_function(self, d):
        names = d["names"]
        params = []
        for i, p in enumerate(d["params"]):
            n = names[i] if i < len(names) and names[i] else ""
            params.append(fmt(p, n).strip())
        if d["variadic"]:
            params.append("...")
        plist = ", ".join(params) if params else ("void" if d["lang"] == "c" else "")
        if not d.get("prototyped", True):
            plist = ""  # K&R-style declaration
        pre = ""
        if d["static"]:
            pre = "static "
        elif d["c_linkage"] and d["lang"] == "c++":
            pre = 'extern "C" '
        if d["noreturn"]:
            pre += "__attribute__((noreturn)) "
        return pre + fmt(d["ret"], f"{d['name']}({plist})").strip() + ";"

    def emit_enum(self, name, values, underlying, indent):
        lines = [indent + "enum" + (" " + name if name else "") + (" : " + underlying if underlying else "")]
        lines.append(indent + "{")
        prev = None
        for n, v in values:
            if isinstance(v, str):
                try:
                    v = int(v, 0)
                except ValueError:
                    pass
            if isinstance(v, int) and v >= 0x80000000 and v <= 0xFFFFFFFF and (underlying is None or "unsigned" not in underlying):
                v -= 1 << 32
            if isinstance(v, int) and prev is not None and isinstance(prev, int) and v == prev + 1:
                lines.append(f"{indent}    {n},")
            elif prev is None and v == 0:
                lines.append(f"{indent}    {n},")
            else:
                lines.append(f"{indent}    {n} = {v},")
            prev = v
        lines.append(indent + "}")
        return "\n".join(lines)

    def emit_record(self, d, indent):
        head = d["kw"] + " " + d["name"]
        if d.get("template_head"):
            head = d["template_head"] + " " + head
        elif d.get("template"):
            head = "template <> " + head
        s = indent + self.emit_body(d, head, indent, d["qualname"]) + ";"
        if d.get("pack"):
            s = f"#pragma pack(push, {d['pack']})\n{s}\n#pragma pack(pop)"
        return s

    def emit_body(self, body, head, indent, qualname=None):
        """'struct Name : bases { ... }' (no trailing semicolon). head None means anonymous."""
        kw = body["kw"]
        if kw == "enum":
            return self.emit_enum(None, body["enum"], None, indent).lstrip()
        default = "private" if kw == "class" else "public"
        first = head if head else kw
        bases = body.get("bases", [])
        if bases:
            first += " : " + ", ".join(
                ("virtual " if b["virtual"] else "") + (b["access"] + " " if b["access"] != default or True else "")
                + b["name"] for b in bases)
        lines = [first, indent + "{"]
        access = default
        inner = indent + "    "
        for i in hoist_nested(body["items"]):
            a = i.get("access") or default
            if a != access:
                lines.append(f"{indent}{a}:")
                access = a
            w = i["what"]
            if w == "field":
                if "inline" in i:
                    decl = self.emit_body(i["inline"], None, inner) + (" " + i["name"] if i["name"] else "")
                else:
                    decl = fmt(i["type"], i["name"])
                if i["bits"]:
                    decl += f" : {i['bits']}"
                if i.get("align"):
                    decl += f" __attribute__((aligned({i['align']})))"
                if i["static"]:
                    decl = "static " + decl
                    if "const_value" in i:
                        cv = i["const_value"]
                        decl += f" = {cv}"
                        decl = "static const " + decl[len("static "):] if not decl.startswith("static const") and "const" not in decl.split("=")[0] else decl
                comment = f"  // {i['offset']:#x}" if isinstance(i["offset"], int) and not i["static"] else ""
                lines.append(f"{inner}{decl};{comment}")
            elif w == "method":
                lines.append(inner + self.emit_method(i, qualname))
            elif w == "nested":
                lines.append(self.emit(i["decl"], inner))
            elif w == "fwd":
                lines.append(f"{inner}{i['kw'] or 'struct'} {i['name']};")
        lines.append(indent + "}")
        return "\n".join(lines)

    def emit_method(self, m, qualname):
        names = m.get("pnames") or (self.param_names.get(m["linkage"], []) if m["linkage"] else [])
        params = []
        for i, p in enumerate(m["params"]):
            n = names[i] if i < len(names) and names[i] else ""
            params.append(fmt(p, n).strip())
        if m["variadic"]:
            params.append("...")
        sig = f"{m['name']}({', '.join(params)})"
        if "<" in m["name"] and not m["name"].startswith("operator"):
            # an instance of a member function template; the template itself isn't in the DWARF
            s = fmt(m["ret"], sig) if m["ret"] else sig
            return f"// template instance: {s}{' const' if m['const'] else ''};"
        s = fmt(m["ret"], sig).strip() if m["ret"] else sig
        if m["const"]:
            s += " const"
        pre = ""
        if m["static"]:
            pre = "static "
        if m["virtual"]:
            pre = "virtual "
        if m["explicit"]:
            pre += "explicit "
        if m["virtual"] == "DW_VIRTUALITY_pure_virtual":
            s += " = 0"
        comment = ""
        if m["vindex"]:
            idx = m["vindex"].split()[-1]
            comment = f"  // vtable {int(idx, 16)}"
        return pre + s + ";" + comment


# ---------------------------------------------------------------------------------------------------------------------
# Layout checks


def layout_checks(emitter, path, wanted=None):
    """static_asserts for sizeof/offsetof of every complete, named, non-template type in a header (only those
    wanted(qualname) accepts, if given)."""
    lines = []
    for d in sorted(emitter.by_file[path], key=lambda d: d["line"]):
        if d["kind"] != "record" or not d.get("size") or d.get("scope") is None or \
                (d.get("template") and not d.get("tparams")):
            continue
        if wanted and not wanted(d["qualname"]):
            continue
        if "(anonymous" in d["qualname"]:
            continue
        add_record_checks(lines, d["qualname"], d)
    for d in emitter.by_file[path]:
        if wanted and not wanted(d.get("qualname") or ""):
            continue
        if d["kind"] == "typedef" and "inline" in d and d["inline"]["kw"] != "enum" and d["inline"].get("size") \
                and d.get("scope") is not None:
            add_record_checks(lines, d["qualname"], d["inline"])
        if d["kind"] == "enum" and d.get("size") and d.get("name") and d.get("scope") is not None:
            lines.append(f'static_assert(sizeof({d["qualname"]}) == {d["size"]}, "{d["qualname"]}");')
    return lines


# Full-width bitfields (`uint32 x : 32`): clang writes them to the DWARF like plain members (no bit size), but
# offsetof() can't take them. CEntity::CFlags::bdummy is one: only as a bitfield do CFlags' writes become the 64-bit
# read-modify-writes the original makes.
FULL_WIDTH_BITFIELDS = {"CEntity::CFlags::bdummy"}


def add_record_checks(lines, qn, d):
    alias = f"check_t{len(lines)}"  # offsetof is a macro, so template arguments' commas need hiding
    lines.append(f"typedef {qn} {alias};")
    lines.append(f'static_assert(sizeof({alias}) == {d["size"]}, "{qn}");')
    for i in d["items"]:
        if i["what"] == "field" and not i["static"] and not i["bits"] and i["name"] and isinstance(i["offset"], int) \
                and f"{qn}::{i['name']}" not in FULL_WIDTH_BITFIELDS:
            lines.append(f'static_assert(offsetof({alias}, {i["name"]}) == {i["offset"]}, "{qn}::{i["name"]}");')
        if i["what"] == "nested" and i["decl"]["kind"] == "record" and i["decl"].get("size") \
                and not i["decl"].get("template") and i["access"] in (None, "public"):
            add_record_checks(lines, i["decl"]["qualname"], i["decl"])


# ---------------------------------------------------------------------------------------------------------------------


def build_model(binary):
    st = os.stat(binary)
    cache = os.path.join("build", ".cache", f"dwarf2h-{os.path.basename(binary)}-{st.st_size}-{int(st.st_mtime)}.pickle")
    try:
        with open(cache, "rb") as f:
            return pickle.load(f)
    except (OSError, pickle.PickleError, EOFError):
        pass
    ex = Extractor()
    n = 0
    for cu, index in iter_cus(binary):
        ex.process(cu, index)
        n += 1
        if n % 50 == 0:
            print(f"  {n} compile units...", file=sys.stderr)
    model = {"decls": ex.decls, "system_types": ex.system_types, "param_names": ex.param_names,
             "declared": ex.declared}
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(model, f, protocol=pickle.HIGHEST_PROTOCOL)
    return model


def instance_checks(emitter, outdir):
    """[(instance, source)]: each rebuilt template instantiated with the DWARF's arguments, its layout asserted."""
    out = []
    for g, insts in emitter.generics:
        home = g["file"]
        for d in insts:
            if not d.get("size"):
                continue
            incs = [home]
            for q, _ in template_arg_deps(d["qualname"], True):
                own = emitter.owner_file(q, home)
                if isinstance(own, str) and own not in incs:
                    incs.append(own)
            lines = []
            add_record_checks(lines, d["qualname"], d)
            src = "#include <stddef.h>\n#define private public\n#define protected public\n#define class struct\n"
            src += "".join(f'#include "{os.path.abspath(os.path.join(outdir, i))}"\n' for i in incs)
            src += "\n".join(lines) + "\n"
            out.append((d["qualname"], src, sum(1 for l in lines if l.startswith("static_assert"))))
    return out


def defined_in(path):
    """wanted() for a hand-written header: the types it defines (a class, struct or union with a body, or a
    typedef), by their outermost name."""
    with open(path) as f:
        text = f.read()
    names = set(re.findall(r"\b(?:class|struct|union)\s+(\w+)[^;{(]*\{", text))
    names |= set(re.findall(r"\btypedef\b[^;]*?(\w+)\s*;", text))
    return lambda qn: qn.split("<")[0].split("::")[0] in names


def check(outdir, paths, emitter, jobs, partial=False):
    """Compile each header on its own, then its layout checks. Returns {path: (header_ok, checks_ok, n_checks)}.
    partial: the headers are hand-written (src/), so only the types each one defines are checked."""
    import concurrent.futures
    import tempfile

    cc = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cc.sh")
    tmp = tempfile.mkdtemp(prefix="dwarf2h-")
    # the Linux NDK clang: these are syntax and layout checks, the same with either build, and they include the
    # headers by absolute path, which the Windows clang.exe under wine reads as a path on its own drive
    env = dict(os.environ, GTASA_CLANG="linux")

    def one(i, path):
        is_c = all(d.get("lang") == "c" for d in emitter.by_file[path] if "lang" in d) and \
            any("lang" in d for d in emitter.by_file[path])
        ext = ".c" if is_c else ".cpp"
        src = os.path.join(tmp, f"h{i}{ext}")
        with open(src, "w") as f:
            f.write(f'#include "{os.path.abspath(os.path.join(outdir, path))}"\n')
        r = subprocess.run([cc, src, os.devnull, "-fsyntax-only", "-w", "-ferror-limit=5"],
                           capture_output=True, text=True, env=env)
        ok = r.returncode == 0
        err = r.stderr if not ok else ""
        checks = layout_checks(emitter, path, defined_in(os.path.join(outdir, path)) if partial else None)
        cok = None
        if ok and checks and not is_c:
            src2 = os.path.join(tmp, f"l{i}.cpp")
            with open(src2, "w") as f:
                # libc++'s <math.h> (it brings <type_traits>) and <new> first: the macros below would break their
                # templates
                f.write("#include <stddef.h>\n#include <math.h>\n#include <new>\n"
                        "#define private public\n#define protected public\n#define class struct\n")
                f.write(f'#include "{os.path.abspath(os.path.join(outdir, path))}"\n')
                f.write("\n".join(checks) + "\n")
            r = subprocess.run([cc, src2, os.devnull, "-fsyntax-only", "-w", "-ferror-limit=0"],
                               capture_output=True, text=True, env=env)
            cok = r.returncode == 0
            if not cok:
                err = r.stderr
        return path, ok, cok, len(checks), err

    def inst(i, name, src, n):
        path = os.path.join(tmp, f"t{i}.cpp")
        with open(path, "w") as f:
            f.write(src)
        r = subprocess.run([cc, path, os.devnull, "-fsyntax-only", "-w", "-ferror-limit=5"],
                           capture_output=True, text=True, env=env)
        return name, r.returncode == 0, n, r.stderr

    results, instances = {}, {}
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for path, ok, cok, n, err in pool.map(lambda a: one(*a), enumerate(paths)):
            results[path] = (ok, cok, n, err)
        jobs_ = [(i, *x) for i, x in enumerate(instance_checks(emitter, outdir))]
        for name, ok, n, err in pool.map(lambda a: inst(*a), jobs_):
            instances[name] = (ok, n, err)
    return results, instances


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("binary")
    ap.add_argument("-o", "--out", default="build/dwarf-headers")
    ap.add_argument("--check", action="store_true", help="compile every header and its layout checks")
    ap.add_argument("--only", help="only write/check headers whose path contains this")
    ap.add_argument("--check-src", metavar="DIR", help="check the hand-written headers in DIR (src) instead: each "
                    "compiles on its own and the types it defines have the DWARF's layout")
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count())
    args = ap.parse_args()

    # the checks compile for the binary's architecture (tools/cc.sh's GTASA_ARCH): arm64 for an ELF64
    # (lib/arm64-v8a), armv7 otherwise, unless GTASA_ARCH is set
    with open(args.binary, "rb") as f:
        elf64 = f.read(5)[4:5] == b"\x02"
    os.environ.setdefault("GTASA_ARCH", "arm64" if elf64 else "armv7")

    model = build_model(args.binary)
    em = Emitter(model)
    if args.check_src:
        return check_src(args, em)
    paths = sorted(p for p in em.by_file if not args.only or args.only in p)
    for p in paths:
        dst = os.path.join(args.out, p)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "w") as f:
            f.write(em.header(p))
    print(f"wrote {len(paths)} headers to {args.out}")
    print(f"{len(em.generics)}/{len(em.generics) + len(em.generic_failures)} templates rebuilt from their instances"
          + "".join(f"\n  not rebuilt: {b}: {why}" for b, why in sorted(em.generic_failures.items())))

    if args.check:
        res, inst = check(args.out, paths, em, args.jobs)
        hdr_ok = sum(1 for r in res.values() if r[0])
        with_checks = [r for r in res.values() if r[1] is not None]
        lay_ok = sum(1 for r in with_checks if r[1])
        nchk = sum(r[2] for r in with_checks if r[1])
        log = os.path.join(args.out, "check.log")
        with open(log, "w") as f:
            for p, (ok, cok, n, err) in sorted(res.items()):
                status = "OK" if ok and cok in (None, True) else "HEADER" if not ok else "LAYOUT"
                f.write(f"{status}\t{p}\n")
                if err:
                    f.write("".join("\t" + l + "\n" for l in err.splitlines()[:20]))
            for name, (ok, n, err) in sorted(inst.items()):
                f.write(f"{'OK' if ok else 'INSTANCE'}\t{name}\n")
                if err:
                    f.write("".join("\t" + l + "\n" for l in err.splitlines()[:20]))
        print(f"{hdr_ok}/{len(res)} headers compile on their own")
        print(f"{lay_ok}/{len(with_checks)} layout checks pass ({nchk} asserts in passing files); details in {log}")
        iok = [v for v in inst.values() if v[0]]
        print(f"{len(iok)}/{len(inst)} template instances match the DWARF layout ({sum(v[1] for v in iok)} asserts)")


def check_src(args, em):
    paths = sorted(p for p in em.by_file if (not args.only or args.only in p)
                   and os.path.isfile(os.path.join(args.check_src, p)))
    res, _ = check(args.check_src, paths, em, args.jobs, partial=True)
    bad = 0
    for p, (ok, cok, n, err) in sorted(res.items()):
        status = "OK" if ok and cok in (None, True) else "HEADER" if not ok else "LAYOUT"
        bad += status != "OK"
        print(f"{status}\t{p}\t({n} asserts)")
        if err:
            print("".join("\t" + l + "\n" for l in err.splitlines()[:12]), end="")
    print(f"{len(res) - bad}/{len(res)} headers in {args.check_src} compile and match the DWARF's layouts")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
