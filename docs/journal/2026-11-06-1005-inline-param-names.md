# 2026-11-06: header inlines' parameter and local names from the original's DWARF

**Done.** Compared the parameter and local names of every header function with a named DIE (the abstract origin
of an inline, or an out-of-line copy) in the original against ours, over the whole tree, and renamed the ones that
differ: `CVector(float x, float y, float z)` (ours had `X`, `Y`, `Z`), `CVector2D(x, y)`, `CRect(pos, size)`,
`CPool`'s constructors (`pName`), `Init(nSize, pPool, pFlags)` and `Empty` (its counter is `C`), `Route.h`,
`Events.h`, `PtrList.h`, `Endianness.h`, `Accident.h`, `VehicleAnimGroupData.h`, `MobileMenu.h`'s settings
templates, the RenderQueue headers (`RQMatrix`, `RQVector`, `RQBuffer`, `RQRenderTarget`, `emutypebuffer.h`,
`batexdb.h`) and the task headers' inline `Serialize`/`CreateTask`/`Clone` bodies. Names only: both builds stay
identical.

**Learned.**
- `tools/dwcmp.py` pairs an inlined callee's locals by name (`inlined-missing:`), but not its parameters, and a
  header inline that's only ever inlined has no function of its own to compare, so names in widely included
  headers went unchecked. The comparison that finds them: stream `llvm-dwarfdump --debug-info` of the original and
  of every `build/cc` object, key each subprogram DIE that isn't a declaration or a concrete inlined/abstract-origin
  copy by its linkage name (through `DW_AT_specification` to the declaration's when the definition has none), and
  compare the parameter lists and local name sets per key, keeping the functions whose parameters' `DW_AT_decl_file`
  is a header (~20 s for both sides).
- The task headers' `Serialize` bodies were macros in the original: all their locals share one declaration line
  (`slot`, `entType`, `tmp`, ...).
- Renaming exposes type differences dwcmp couldn't pair before (`--types`): `bhold` (int8 in the original),
  `fall` and `mcol` (uint8), `CPtrNodeSingleLink::Remove`'s `pPrev` (`CPtrNodeSingleLink *`) and
  `CTaskComplexSeekEntityAnyMeans::Clone`'s `p` (`CTask *`) are bools/other pointer types in ours.

**Left** (the names differ because the bodies do, so not renamed): locals only the original declares in
`RQ_PopFromQueueAligned` (`ret`; its body doesn't call `RQ_PopFromQueue`), `EndianBuffer::Get`/`GetPointer`
(`result`), `CIplStore::IsIgnored` (`pIplDef`), `RQMatrix::Apply` (`ret`), `CEffectUserList::AddUserByType`
(`bFoundSlot`), `CPtrListSingleLink`/`CPtrListDoubleLink::Remove(void *)` (`pOldNode`), `SArray::Clear` and
`CVehicleAnimGroup()` and `OSArray::Remove(index, count)` (a loop counter `i`: a loop where ours has none),
`CTaskSimpleHoldEntity::Clone` (`pClone`), `CTaskComplexSeekEntityAnyMeans::CreateFirstSubTask` (`pTargetVehicle`,
`fCruiseSpeed`, `iMode`, `iDesiredCarModel`); locals only ours declares in `GetDriverViewMult` (`fMult`),
`RpGeometryGetNum2dEffects` (`pData`), `RQMatrix::operator*=` (`new11`...) and
`CTaskComplexEnterCarAsPassengerWait::Serialize` (`pedRef`).
