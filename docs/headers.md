# Headers from DWARF

`tools/dwarf2h.py` generates C/C++ headers for every type, global and function the game declares, from the DWARF in
`libGTASA.so`. They're **generated, not committed**: they live in `build/dwarf-headers/` and are rebuilt from the
binary.

**Decided (2026-10-18): the generated headers are a reference, not the source.** The project's headers are written by
hand, using the generated ones for layouts, declarations and names, and checked against the DWARF the same way.

```sh
python tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so            # writes build/dwarf-headers (~25 s, cached after)
python tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --check    # also compiles every header and its layout checks
python tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --only Maths/   # just some headers
```

It parses `llvm-dwarfdump --debug-info` as a stream (5 s for the dump, ~20 s to process), which is far faster than
pyelftools. The merged model is cached in `build/.cache/dwarf2h-*.pickle`; delete it after changing the extractor.

## Layout

One header per original file, mirroring the original tree. Paths are normalised (`AndNSight/../../RWMBR` becomes
`RWMBR`, backslashes become slashes) and case variants merged, since they're Windows paths (`Matrix.h` and `matrix.h`
are one file; the most common spelling wins).

| Original | Generated |
|---|---|
| `C:/Projects/GTASANew/Code/...` | `Code/...` |
| `C:/Projects/GTASANew/RWMBR/...` | `RWMBR/...` |
| `C:/Projects/OSWrapper/...` (and one stray `GTASANew/OSWrapper`) | `OSWrapper/...` |
| `C:/Projects/GTASANew/SC/...` | `SC/...` |
| `C:/NVPACK/android-ndk-r15c/...` | not generated; becomes `#include <...>` |
| A source file, e.g. `Code/Core/General.cpp` | `Code/Core/General.cpp.h`: types local to that file, and the functions and globals defined there |
| A template | Its definition, rebuilt from its instances, in its own header (see [Templates](#templates)) |
| A template that can't be rebuilt (none at the moment) | Explicit specializations in `<template header>.inst/`, primary declarations in `.inst/templates.h` |

Within a header, declarations are in original line order. Classes keep `class`/`struct`, member order (data and
methods interleaved by line), access, `virtual` with the vtable slot as a comment, `static`, `const`, `explicit`,
bitfields, and member offsets as comments. Parameter names come from the function definitions where any compile unit
has one. Free functions in C++ units without a mangled name are `extern "C"`.

Anonymous enums (`enum { NO_ERR_SUCCESS, ... };`, `CVehicleAnimGroup`'s `DOOR_TIME_*`) are emitted too, at namespace
scope or nested in their class (public, like every nested type), under a `// anonymous enum, <file>:<line>` comment
with their `DW_AT_decl_file` and line. The ones that are a copy of another enum are left out: a compile unit that uses
only the enumerators of `typedef enum { ... } Name` or of a member's `enum { ... } m_x` has the enum without the
typedef or the member, so an anonymous enum with the same enumerators as a named, typedef'd or member enum is dropped.
Anonymous enums local to a function aren't emitted (nor are named ones).

Includes are derived from use: a type used by value (member, base, typedef target) includes its header; one used only
through a pointer or reference gets a forward declaration, except nested types, which can't be forward-declared.

## Checking

`--check` compiles every header on its own (`tools/cc.sh -fsyntax-only`), then, for each header that compiles, a file
with `static_assert`s of `sizeof` and every non-bitfield member `offsetof` against the DWARF. Each rebuilt template is
also instantiated with every argument list the DWARF has, and that instance's layout asserted the same way. Results go
to `build/dwarf-headers/check.log`.

Current result (2026-10-18):

| | |
|---|---|
| Headers generated | 1,179 |
| Compile on their own | **1,167 / 1,179** (99.0%). All game (`Code/`) headers but one |
| Layout checks pass | **666 / 667** headers with complete types, **13,878** asserts |
| Templates rebuilt | **12 / 12** |
| Template instances matching the DWARF | **101 / 101**, 588 asserts |

Compiling `experiments/flags/Matrix.cpp`'s functions against the generated `Maths/matrix.h` instead of its hand-written
class gives the same 20/22 matches, so the headers are usable for matching.

## What DWARF can't give

| Missing | What the generator does |
|---|---|
| Macros (no `-g3`) | Nothing. Constants that were `#define`s are gone |
| Inline function bodies (`CVector::MagnitudeSqr`, `CMatrix::GetRight`, ...) | Declared, not defined. They have to be written |
| Default arguments | Not emitted |
| Template definitions | Only instances exist; definitions are rebuilt from them (see [Templates](#templates)). Member function template instances (`Get<unsigned int>`) become comments. Templates used but never defined (`SArray`, `EndianValue`) get a primary declaration guessed from an instance |
| Access of nested types | clang doesn't record it; nested types are emitted `public` |
| The original `#include` structure | Derived from use instead |
| Variables local to a source file (`static`) | Emitted as comments: they're definitions, and a `const` one needs its initialiser, which isn't in the DWARF |
| Full-width bitfields (`uint32 bdummy : 32`) | clang writes them like plain members (no bit size), so they come out as plain members. It matters: `CEntity::CFlags` only gets the original's 64-bit read-modify-writes (`ldrd`/`strd` at `m_nFlags`) with `bdummy` a bitfield, which puts all of CFlags in one storage unit. The layout check skips `offsetof` for the ones listed in `FULL_WIDTH_BITFIELDS` |
| `#pragma pack` | **Inferred**: a record whose member offsets or size don't fit natural alignment gets the largest `#pragma pack(N)` that reproduces them. Three records need it: `CObjectSaveStructure` (pack 2), `TextureListingContainer` and `TextureDatabaseEntry` (pack 1) |

## Templates

DWARF only has template instances, each with its arguments (`DW_TAG_template_type_parameter`). The generator renders
every instance three ways: concretely; with every argument replaced by its parameter name; and with only the
arguments that can't be confused with unrelated types replaced (classes, pointers, enums; not `int` or `unsigned
int`). Then, member by member:

- If the concrete type differs between instances, the member depends on the parameters.
- Otherwise, the instances whose arguments are unambiguous decide. An instance is ambiguous if an argument is
  `int`-like or two arguments are the same type (`CPool<CBuilding, CBuilding>` can't tell `T` from `S`). Ambiguous
  instances only add members the definition doesn't explain; that's checked by instantiating the definition with
  their arguments and comparing.
- Array sizes become a value parameter (`T m_storeArray[SIZE]`), or `sizeof(T)` when that holds for every instance and
  the sizes vary (`typedef uint8 StorageType[sizeof(S)]` in `CPool`).
- Inside the template, `CPool<T, S>::ReturnType` is written `ReturnType`. Other dependent qualified names get
  `typename`.

The rebuilt templates: `CPool`, `CStore`, `CStack`, `CLink`, `CLinkList`, `OSArray`, `TDBArray`, `SArray`,
`EndianPointer`, `ButtonContainer`, `CTaskComplexSeekEntity`, `CTaskComplexSeekEntityAnyMeans`.

A family whose instances can't be reconciled falls back to explicit specializations. That doesn't happen at the moment.

**Limits:** a template with one instance whose arguments are all `int`-like (`EndianPointer<unsigned int>`) can't
show which `unsigned int`s are the parameter; every one is taken as the parameter. Method signatures only seen in an
ambiguous instance keep that instance's types. Bodies of inline member functions are, as everywhere, missing.

## Known failures

The 12 headers that don't compile:

- **11 are third-party libraries built from upstream** (zlib 1.1.3's two different `struct internal_state`s, mpg123,
  OpenAL Soft), so they don't matter.
- **`Code/RwStuff/ClumpLoad.cpp.h`**: `ClumpLoad.cpp` defines its own copy of RenderWare's `rpGeometryList`, which
  clashes with `baclump.cpp.h` when both are included. A genuine duplicate in the original source.

The one layout failure is OpenAL Soft's `ALsource` (`Hrtf` and later members are at the wrong offsets). OpenAL Soft is
built from upstream with its own headers. Cause **unconfirmed**; probably how its `ALIGN(16)` members were declared.

## Hand-written headers

The source headers under `src/` are written by hand at the original paths, partial (what units need so far), with
the generated ones as the reference. Tools for them:

```sh
python tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --check-src src [--only Maths]   # compile + layout checks
python tools/defsites.py lib/armeabi-v7a/libGTASA.so Code/Maths/ [--all]              # where functions were defined
python tools/inline_users.py lib/armeabi-v7a/libGTASA.so 5CRect [-n 3] [--code]       # smallest users of inlines
python tools/refheader.py Code/ModelInfo/ModelInfo.h                                 # start a header from the reference
python tools/gotrefs.py lib/armeabi-v7a/libGTASA.so _ZN17CEntryExitManager4InitEv     # globals a function loads
python tools/inline_code.py lib/armeabi-v7a/libGTASA.so _ZN9CPathNode8GetCoorsEv [-n 3]  # an inline's code in its users
python tools/virtcheck.py lib/armeabi-v7a/libGTASA.so src/Code/Event/Events.h          # in-class virtuals vs the original
```

- `--check-src` compiles each header in `src/` on its own and asserts the DWARF's sizes and member offsets for the
  types it defines.
- **Both architectures:** run it on `lib/arm64-v8a/libGTASA.so` too. It compiles the checks for the binary's
  architecture (an ELF64 makes it set `GTASA_ARCH=arm64` for `tools/cc.sh`), and both must pass.
  - Where the layouts differ, the original's own per-architecture source shows in the two DWARFs:
    - a member or typedef declared on another line (`DWORD`, `CVehicleSaveStructure::m_Matrix`)
    - a member only the arm64 DWARF has (`RpHAnimKeyFrame::padding`, `RtAnimKeyFrameHeader::padding`)
    - pointers at 4-aligned offsets, which means a class packed to 4 (`CObject`, `CPickup`, `CPhone`, `CGarage`;
      `#pragma pack(push, 4)`, which changes nothing on armv7)
  - Conditionals are written `#if defined(__aarch64__)`; the original's macro is unconfirmed.
- **Where a function was defined** is in the DWARF: a definition DIE that points at its declaration
  (`DW_AT_specification`) carries its own file and line when they differ, and none when it was defined in the class
  body. So `defsites.py` tells inline-in-the-header (and the line) from out-of-line in a `.cpp`, which decides what
  a header must define. Functions no unit defines were never used and don't matter for matching.
- **Inline bodies can only be checked through their users**: none of the maths inlines exists out of line in the
  original. `inline_users.py` lists the smallest functions that inlined each one; reproducing one checks the inline's
  shape, and reading its disassembly often settles it (constants, operand order).
- **An inline body's own calls are in the DWARF too**: every inlined copy records the inlines it called in turn
  (`DW_TAG_inlined_subroutine` under the copy) and its locals, so `tools/dwcmp.py` over every compiled object, its
  `in CALLER` lines counted by inline, shows which header bodies differ from the original's in every user (the
  same code, another source): `CVector::Magnitude` calls `MagnitudeSqr()`, `CPool::GetSlot` tests the flag itself,
  `CEntity::GetBoundRadius` goes through `CModelInfo::GetBoundingBox`
  (`docs/journal/2026-10-31-1329-header-inline-calls.md`). A call whose code is only address arithmetic
  (`CMatrix::GetTranslate`, `GetRight`) leaves no record where it folds into a load's offset, so its absence proves
  nothing; a record in some copies and not others means it was called and folded away in the others
  (`CBoundingBox::GetBoundRadius` in 24 of 34 copies).
- File names keep the original case even where the original's own `#include`s disagree (it was built on Windows):
  `matrix.h` is lower case, `Quaternion.h` is not (`quaternion.h` in some units' DWARF).

**Maths headers (issue #1).** `Maths.h`, `Vector.h`, `Vector2D.h`, `Rect.h`, `matrix.h`, `Quaternion.h`, and the
RenderWare types they use (`ostypes.h`, `batypes.h`, `bamatrix.h`, `rtquat.h`); all pass `--check-src`. Inline
bodies **confirmed** from their users' code: `CRect::Init` (left/bottom `1e6`, top/right `-1e6`),
`CMaths::SinTabel`/`CosTabel` (`ms_SinTable[(UInt8)(a * 256 / TWOPI [+ 64])]`), `Abs` (`fabsf`), `Min`/`Max`
(`vmin`/`vmax`; an `if` and two returns defined after the class, as their line rows say: #2512), `MultNorm`
(`a * b`), `RecipSqrt(f)` calling `RecipSqrt(1, f)` = `n / Sqrt(d)`; and `CVector()` empty (`ColLine`). Then
through the `Code/Maths` units (#143): `CMatrix()` is inline (clears `m_pRwMat`/`m_owner`), `InitSlerp` tests
`*pTheta != 0.0f` (with `== 0` the compiler merges it with `Slerp`'s test),
`CQuaternion::Copy`, `DotProduct`s, `CMaths::Min`, `RecipSqrt`, `MagnitudeSqr`, `GetForward`/`GetUp`/`GetTranslate`.
The rest are **unconfirmed**: the usual shapes, to be checked as units use them.

Learned on the way (they apply to all units):

- `DW_AT_inline` on a function defined in a `.cpp` means only that it was inlined somewhere in that unit, not
  that it was declared `inline`: such functions are ordinary global symbols too (`CMatrix::Attach`).
- **Without fast-math the compiler keeps the source's order of floating-point operations**, so `tx + a + b + c`
  and `a + b + c + tx` differ, and whether a value goes through a local (`CVector r; r.x = ...; return r;`) changes
  the schedule. Loads and stores through pointers that may alias also stay in source order, which gives the
  statement order away.
- **Operand order comes from LLVM's Reassociate pass**, even without fast-math: it orders the operands of every
  commutative operation by rank, lowest first, ties keeping the source order. A load's or call's rank is its
  position in the function; an arithmetic result ranks one above its highest operand. So the order of the operands
  in the original's code says where its loads and calls were: `CMatrix::RotateY` matched once `cos` came first,
  then the x components were read, then `sin`, then the z components. `tools/permuter.py` searches such orders
  automatically (statements between `// PERMUTE BEGIN`/`END` lines, scored by differing instructions); it found
  `CMatrix::Rotate` and `CQuaternion::Set(float, float, float)` in minutes. The orders it finds compile identically
  but aren't necessarily the original's.
- **Function order in the object is LLVM's creation order**: a function is created when it's first referenced (a
  call, even one that gets inlined) or defined, so one used before its definition lands right after its first user.
  A unit's functions must therefore be defined in the original's source order (its DWARF line numbers, from
  `tools/defsites.py`) to get the original's layout: `funcdiff.py` compares functions one by one and can't see it,
  but `make` does.
- `-(a * b)` and `-a * b` differ: the first folds into a subtraction where it's added, the second gives `vnmul`.
- A `memcpy` and a `memmove` of the same 64 bytes compile differently when inlined after other stores; `CMatrix`'s
  assignment copies with `memmove`.
- **A 12-byte struct copy is never `ldm`/`stm`**: with NEON, `memcpy` of 12 bytes is lowered as 8+4 (`vldr d16`),
  and CodeGenPrepare raises a stack temporary's alignment to 8 for it. Where the original copies 3 words with
  `ldm`/`stm` (7 places after a `CrossProduct` call, e.g. `CVehicleRecording::RestoreInfoForMatrix`), the source
  copied component by component (`m.xz = up.x; ...`), which InstCombine turns into integer moves and the
  load/store optimizer merges. In `CCompressedMatrixNotAligned::DecompressIntoFullMatrix` the vector must also be
  a local declared apart and assigned (`CVector ThirdVec; ... ThirdVec = CrossProduct(...); m.xz = ThirdVec.x; ...`,
  as the DWARF's `ThirdVec` on its own line says): initialising it from the call (`CVector up = CrossProduct(...)`)
  left the `ldm` after the inlined `Reorthogonalise`'s first loads (22 instructions different), which an empty memory
  barrier used to stand in for (`docs/symptoms/assigned-vector-copy-keeps-its-loads-in-place.md`).
- `CMatrix::ConvertToEulerAngles`/`ConvertFromEulerAngles` are Ken Shoemake's Euler-angle code (Graphics Gems IV),
  `EulSafe`/`EulNext` string macros and all.

**RenderWare headers (issue #2).** The 44 RenderWare headers the game's headers include, closed over their own
includes (one `OSWrapper` header comes along), under `src/RWMBR/SDK/`; all pass `--check-src`. RenderWare is C
(compiled as C++), so these are the reference headers with the generator's comments removed, plus each file's API:
the prototypes the generator put in `X.cpp.h` (the functions defined in `X.cpp`) go at the end of `X.h`, the way
the SDK declares them. One global moved by hand to avoid an include cycle (`_rpSkinGlobals`, into `skin.h`). The
only inline functions in this set: `RwRGBA()` (empty; it has no symbol) and `RQVector`'s six; `RQVector::Set`
(returns whether anything changed) and `normalizeXYZ` (no zero check) are **confirmed** from their users, the rest
unconfirmed. First user: `src/Code/Renderer/color.cpp` (`CRGBA`). RenderWare's own units will need more of its
headers (`gl2toes2`, `rq`, `pipe`), with their inline functions.

**Entity hierarchy (issue #3, in progress).** `CPlaceable`, `CEntity`, `CPhysical`, `CBuilding`, `CObject`, `CPed`,
`CVehicle`, `CAutomobile`, `CBike` and the game headers they need (model infos, audio entities, weapons, path
finding, templates...), from the reference headers. Game headers don't get the `X.cpp.h` declarations (its data
definitions and free functions need headers that would include them back); units add those as they need them. All
117 headers in `src/` pass `--check-src`, and **all 25 vtables match the original's** (`tools/vtables.py`: clang's
`-fdump-vtable-layouts` against the original's `_ZTV` symbols, slot by slot).

**All the set's inline functions have bodies now** (about 600, templates counted per instance), written from their
users' code: the in-class virtuals from their out-of-line copies, the rest from their inlined copies
(`tools/inline_code.py`) and checked, where one is small enough, by reproducing a user. **Confirmed** (a reproduced
function or an out-of-line copy matches):

| Header | Confirmed through |
|---|---|
| `Core/Placeable.h` | `CTrafficLights::FindOrientationForTrafficLightType`, `_CalcDistanceSqrToEntity` (`TransformIntoWorldSpace`) |
| `Core/Entity.h`, `Core/Physical.h` | `CWorld::Remove`, `CPhysical::SkipPhysics` |
| `Vehicles/Vehicle.h`, `Automobile.h`, `Bike.h` | the virtual defaults' and overrides' out-of-line copies; `CCarEnterExit::IsDriverDoorFlag`; `CHeli::GenerateHeli`'s inlined `SetMatrixForOrientation` |
| `Peds/Ped.h` | `CPed::PreRender`, `CPed::GetWeaponSkill` (`CWeaponInfo::GetRequiredSkillStat`) |
| `ModelInfo/BaseModelInfo.h`, `AtomicModelInfo.h`, `ClumpModelInfo.h` | `SetBaseModelInfoFlags`, `SetAtomicModelInfoFlags`, `SetClumpModelInfoFlags`, `ScaleLODDistance`, `CAtomicModelInfo::GetAtomicFromDistance`, the virtuals' copies |
| `ModelInfo/VehicleModelInfo.h`, `PedModelInfo.h` | the virtuals' copies; `CModelInfo::AddPedModel`, the ped model store's destructor |
| `Templates/LinkList.h`, `Pool.h`, `Store.h` | `CCollision::Init`/`Shutdown`/`RemoveTrianglePlanes`, `CVisibilityPlugins` (2), nine pool users, `COctTree::InitPool`/`ShutdownPool`, `CEntryExitManager::Init` |
| `Control/pathfind.h` | `CPathFind::AddNodeToList`, `RemoveNodeFromList`, `MarkRoadNodeAsDontWander` |
| `Collision/ColPoint.h` | `CColPoint::operator=` |
| `Core/Camera.h` | `CCamera::IsSphereVisible`'s 624-byte out-of-line copy |
| `Audio/AEPedSpeechAudioEntity.h`, `Buildings/Building.h` | the virtuals' copies |

The rest follow their inlined copies but no reproduced user covers them yet (**unconfirmed**; plain accessors
mostly). Constants the DWARF lacks (entity types and statuses, `MI_*` model info flags) are defined next to their users
with where they come from; values taken from re3 are marked unconfirmed. The rest of the set's inlines are declared
only: a unit that uses one still compiles (to a call) and must add the body. Learned on the way:

- **In-class virtual functions have out-of-line copies** (weak, for the vtable), so their bodies can be read
  straight from the original: most of `CVehicle`'s and `CBaseModelInfo`'s defaults are `bx lr` or `movs r0, #0`.
  **But virtuals defined in a `.cpp` have copies too** (strong ones): check `defsites.py` before giving a virtual
  a body in the header (corrected in #5, see below).
- **Which unit emits a class's weak copies depends on the header**: a class whose virtuals are all inline in the
  class has no key function, so every unit that uses its vtable emits weak copies of them (and the first one linked
  wins); declaring one virtual out of line makes the unit that defines it the only one. So making a virtual inline
  changes other units' objects too: a unit can gain copies it doesn't match yet (they're discarded at link, but
  funcdiff counts them), or lose ones it needs. Two pull requests that each make a class's members inline in
  different places merge into duplicate members; check the class in the merged header.
- **An inline's own code inside a big user** is in the DWARF: its `DW_TAG_inlined_subroutine` has `DW_AT_low_pc`/
  `high_pc` or `DW_AT_ranges` (stream `llvm-dwarfdump --debug-info` and grep for the inline's linkage name). That's
  how `CVehicle::SetMatrixForOrientation`'s store order (`xz, yz, zx, zy, zz`, then cos before sin) and
  `CPool::New` were read.
- **The DWARF of an inlined call names its locals and lines**, which gives the shape: `CLinkList::InsertSorted`
  has `pLink` and `pNewLink` and calls a free `operator>=` (from `VisibilityPlugins.h`) before `CLink::Remove`, so
  it finds the position first and takes a free link after.
- **A file-static global is addressed PC-relative, not through the GOT**: `COctTree`'s pool is `static
  gOctTreePool` (`_ZL` in the symbol table, LOCAL); declared as a class member it costs an extra load.
- **Where a loop bound comes from matters**: `CPool(int32 nSize, ...)` loops to the parameter; looping to `m_nSize`
  reloads it after every flag store (a byte store may alias it). In a small probe the compiler turns the same
  loop into a `memset`, so judge such code in its real context.
- `CLink::Remove` relinks the next link before the previous one; the opposite order compiles differently.
- **An explicit `inline` on an in-class definition changes inlining**: clang gives a function the inline-hint
  threshold (325 instead of 225) only when `inline` is written, and in-class definitions don't get it implicitly.
  `CCamera::IsSphereVisible(posn, radius, pMat)` is only inlined twice into `IsSphereVisible(posn, radius)`, as in the
  original, when declared `inline bool IsSphereVisible(...)` in the class. When a reproduced user calls a small
  inline the original inlined, try the keyword.
- **`CVector(const RwV3d &v)` initialises its base** (`: RwV3d(v)`), a memberwise copy (8+4 bytes): copying the
  components gives three integer moves instead (`_CalcDistanceSqrToEntity`). The maths units don't use it.
- **A switch with a default value through a variable** (`bool bResult = false; switch ... case X: bResult = true;
  break; ... return bResult;`) compiles differently from `default: return false;`: the original sets the register
  before the jump table (`CAutomobile::IsDoorReady(uint32)`).
- **Stores to independent fields can come out in the reverse of source order** (`CVehicleModelInfo::Init`,
  `SetMatrixForOrientation`'s zeros): the order to write is the one that reproduces the original, not its order.
- **A static (internal) function that returns a float returns it in `s0`**, since nothing outside sees its calling
  convention; a reproduction that takes its address (to keep it) returns in `r0`. That last move is the only
  difference to expect.
- Constants the code uses aren't always the macros: `CSimpleTransform::GetReverseHeading` adds `3.14159f`, not
  `PI` (3.1415927f); vehicle missions 57-59 can't be replaced; bike handling ids start at 162.

**Core systems (issue #4, PR stacked on #210).** `CPools`, `CTimer`, `CGeneral`, `CWorld`, `CStreaming`, the time,
weapon and LOD model infos, and what they need (`Sector.h`, `PtrList.h`, `EntryInfoNode.h`, `copped.h`); 130
headers pass `--check-src`, 30/30 vtables match, and every inline function they define has a body. **Confirmed**:
`CPools::GetPed`/`GetPedRef`; `CGeneral`'s random ranges through `CAEAudioUtility`'s wrappers (the float range
scales `rand()` by 2^-31, the int range a 16-bit number by 2^-16, `min + (max - min) * ...`); `CStreaming`'s
resource bases (collision 25000, IPL 25255, animations 25575, scripts 26230) in their users; `CWorld`'s scan code and
the entry info lists through `CPhysical::CheckCollision_SimpleCar`; the pointer lists through **all of
`Core/PtrList.cpp`, which matches and builds from source** (part of #131). `CWorld::GetSector` clamps to the grid,
`GetLodPtrList` doesn't. Friends the DWARF doesn't record are added where the inlines reach protected members
(`CEntryInfoNode`/`CEntryInfoList`, the pointer lists and nodes, `EndianPointer`/`EndianBuffer`).

**Tasks and events (issue #5, PR stacked on #4's).** `CTask`/`CTaskSimple`/`CTaskComplex`, `CTaskTimer`/
`CTickCounter`, `CTaskManager`, `CEventHandler`, `CEventGroup`, `SArray` and the ~120 event classes of
`Event/Events.h`, plus what their inline bodies reach: `CPedIntelligence` and its scanners, `CPedGroup`,
`CPlayerPed`, `CWanted`/`CCrime`, `CPad`, `CTheScripts`, `CPedGeometryAnalyser`, `IKChainManager_c`, and the task
headers the events cast to (`TaskAnims`, `TaskGoTo`, `TaskCar`, `TaskAttack`, `TaskPolice`, `TaskSeekEntity`,
`TaskCollisionResponse`; these only have the getters the events use, and most of their other inlines are declared
only). 160 headers pass `--check-src`, 253/253 vtables match, the library is identical.

**All the events' in-class virtuals have bodies and match their out-of-line copies** (277, through a probe that
emits every event class's vtable, compared with `funcdiff.py`). The `Clone`s can't match in a probe: the original
inlines the event constructors, which are out of line in `Events.cpp`.

**A first pass wrongly put 102 of `Events.cpp`'s functions in the header** (`AffectsPed`, `TakesPriorityOver`,
`IsCriminalEvent`... of most events): virtuals defined in a `.cpp` have out-of-line copies too, so a copy doesn't
make a virtual in-class. `tools/defsites.py` decides it. Those bodies are now in `wip/Code/Event/Events.cpp`, in
the original's line order, for the `Events.cpp` unit: 92 match (compiled with `-Isrc -Isrc/Code/Event`). The other
ten: two `Clone`s that need the constructors, and eight that differ in register allocation or block layout only
(the logic is confirmed by reading):

- `CEventAcquaintancePed::TakesPriorityOver` and `CEventGunShot::TakesPriorityOver` share a shape: the tail of the
  inlined `CEvent::TakesPriorityOver` allocates `r0` and `r1` the other way round.
- `AffectsPed` of `CEventKnockOffBike`, `CEventVehicleToSteal`, `CEventAcquaintancePedHateBadlyLit`,
  `CEventVehicleOnFire`, `CEventDeadPed` and `CEventSoundQuiet` lay out their early-return blocks differently.

47 of the unit's 149 functions aren't written: the event constructors and the largest `AffectsPed`s. The
`CPedIntelligence` and `CPedGroup` forwarders those bodies inline (`GetTaskActive`, `FindTaskActiveByType`,
`GetCurrentEventType`, `GetNumEventsInQueue`, `GetTaskSecondaryPartialAnim`, `IsPedStuckInAir`, `GetCurrentEvent`,
`GetGroupMembership`...) are **confirmed** through them. The rest are written from their inlined copies
(**unconfirmed**).

`tools/virtcheck.py` now does that check (emit a header's vtables, intersect with `defsites.py`'s out-of-line
functions) and compares the in-class virtuals with the original's copies: over every header in `src/`, 471 match
and only `Clone`s differ. It found one more misplaced body, from #3: `CVehicle::GetDooorAngleOpenRatio(eDoors)`,
which is defined in `Vehicle.cpp` (now declared only).

Guessed, since the DWARF doesn't have them: the task slot enums' names in `TaskManager.h` (the values are in the
code), the name of `Core/ModelIndices.h` (the `MI_*` globals are defined in `ModelIndices.cpp`), a ped creator
type of 2 (a mission char) and an entity status of 12 used as literals, and where `player.cpp`'s free functions
(`FindPlayerPed`...) were declared. Two event members are `mutable` because `AffectsPed` (const) sets them
(`CEventVehicleDied::m_bLeavingVehicle`, `CEventKnockOffBike::m_bWasDriver`); the DWARF doesn't record `mutable`.
Learned on the way:

- **Check a getter's load against its base register**: an inlined getter's copy can load through the object that
  contains the getter's class (`CPedGroupIntelligence::GetGroupDecisionMakerType` reads offset 8 of the group
  intelligence, but its copy loads `0x2c8` from the group). Matching field types catches most of these.
- **A 2D distance leaves `+ 0.0` in the code**: `vDiff.z = 0.0f; vDiff.MagnitudeSqr()` adds the zero literal (no
  fast-math to fold it), which is how the original's 2D checks look (`CEventDanger::AffectsPed`).
- **Two calls that differ in one argument compile to one call with a select**: `if (cop) RegisterCrime(A, ...);
  else RegisterCrime(B, ...);` matched `CEventVehicleHitAndRun::ReportCriminalEvent` (the condition's load comes
  before the call), where a ternary argument didn't.
- **`if (c) return true; return false;` and `return c;` differ** when `c` ends with a call: the first normalises
  the call's result (`cmp`, `movne #1`), the second tail-calls (`IsCriminalEvent`s).
- Bit-field positions: count bits, not fields; `CPedFlags` has a 2-bit `CantBeKnockedOffBike`. Compiling a
  one-line accessor (`return p->m_nPedFlags.bX;`) shows a flag's byte and bit.
- In the generated `X.cpp.h`, globals print as `extern "C"`: a C++ global has no linkage name in the DWARF, so the
  generator can't tell. They're plain C++ globals.
- `llvm-objdump` labels a branch into the PLT with the previous symbol; resolve the target with
  `elfmodel.plt_symbols()`.
- `tools/vtables.py` now also reaches a class whose only virtuals are protected and whose destructor isn't virtual
  (`CEntityScanner`), through a derived class.

**Audio (issue #6, PR stacked on #5's).** Most of it came with #3: `CAESound`, `CAESoundManager`, `CAEAudioEntity`
and the audio entities (`AESoundManager.h`, `AEAudioEntity.h`, `AEWeaponAudioEntity.h`...), with all their inline
bodies. #6 adds `CAEAudioHardware` (`AEAudioHardware.h`, with what it includes: the stream thread, the IOP RPC
types, the OS thread/mutex/semaphore wrappers, and the few OpenAL Soft `alc.h` types it uses, a subset of the
upstream header) and completes the two partial headers of the `AEStreamingDecoder` unit (`AEDataStream.h`,
`AEStreamingDecoder.h`). 167 headers pass `--check-src`; 9/9 audio vtables match; `tools/virtcheck.py` finds the
6 in-class audio virtuals matching and no misplaced bodies; the library is identical. **Confirmed**: `CAESound`'s
`GetCurrentlyInUse`, `GetBankSlotID`, `GetPhysicallyPlaying`, `GetAudioEvent` and `GetpAudioEntity`, through
`CAESoundManager::AreSoundsPlayingInBankSlot` and `AreSoundsOfThisEventPlayingForThisEntity`. Both match, in
`src/Code/Audio/AESoundManager.cpp`; their found-flag is a `Bool8`, since a `bool` gives another loop shape. `GetSoundID` and `GetBankSlotID` also through
`CAESoundManager::RequestNewSound` (they leave no code of their own there, but direct field reads give other code).
The rest of the accessors are plain field reads and writes (**unconfirmed**). `CAESound::GetFrontEnd` and
`CAEDataStream::Seek`/`Close` are inline functions defined in their `.cpp` files, so the headers only declare them.

## Next

- Confirm the remaining inlines as units use them; the RenderWare-internal headers with RenderWare's units.
- Confirm the entity hierarchy's unconfirmed inlines as units use them.
