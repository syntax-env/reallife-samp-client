# 2026-10-31: Renderer.cpp's visibility functions from the line table (#132)

**Done:** `wip/Code/Core/Renderer.cpp` went from 43 to 48 of 50 matching functions. Most were logic
slips in the draft, found by reading the original's branch targets and line-table columns:

| Function | What fixed it |
|---|---|
| `ScanSectorList_ListModelsVisible` | The DWARF has `i` as `const 5`: `int32 i = 5; while (i--)`, with `ppPtrListArray++` inside the `if (*ppPtrListArray)` block (its own line, three tabs). No `== true` on `IsVisible()` (the compare has the condition's column) |
| `RequestObjectsInDirection` | `RwMatrixSetIdentityMacro(&matrix)` (every store on one line and column; flags `undef | const` gives -1); the axes are `xAxis`/`zAxis` per the DWARF |
| `SetupBigBuildingVisibility` | Two slips: out of the time range, `otherModel == -1 || GetModelInfo(otherModel)->GetRwObject()` deletes the object (the draft set `doStream = false` for -1), and an entity whose LOD child was rendered returns `ENTITY_STREAM_MODEL` whether or not it had to create its object |
| `SetupEntityVisibility` | Three slips: `else if (bDontStream)` (column 10 at one tab: chained to the model-type tests, so time models skip it), the first-person store for anything that isn't a boat (`!= VEHICLE_TYPE_BOAT`), and `!IsInCurrentArea() && GetIsTypeVehicle()` (no `!`). Also `!ms_bRenderTunnels && bTunnel` by its columns and the DWARF's `pCam`/`lastCam` scopes |

| `ProcessLodRenderLists` | Rewritten from the DWARF's locals (`pDoRenderList`, `pEntity`, `pLod`, `bAction`) and the line table (`while` loops with `pDoRenderList++` at the end of each body, nested `if (pEntity)`). The do/while's action path ends in `pDoRenderList++; continue;` with the LOD code after it, not in an `else` (lines 2844-2846 are at the `if`'s depth): that gives the original's `orr` exit test |

`SetupMapEntityVisibility`'s first comment now records what the listing says its control flow is.

**Learned:**

- A layout difference (a shared return block placed elsewhere, an if-converted second term) can be a wrong `!`:
  IR branch-weight surgery moved the block but never matched, and the branch targets showed the polarity. Check
  each branch's target against the source before treating a layout difference as a heuristic.
- `GetModelIndex()` compared with constants in one `||` chain gives `ldrh` (InstCombine narrows each compare to
  `i16`); the original's `ldrsh` + `uxth` came back once the boat test's polarity was right, so it wasn't a switch.
- `-S -emit-llvm` output with `uselistorder` directives can fail to parse again ("wrong number of indexes"); strip
  them for codegen-only experiments.

**Next:** `SetupMapEntityVisibility` from its first comment's notes (the flag in r10 looks like a jump-threaded
condition, there's no DWARF local for it; at the 1605 test it equals `pRwObject != NULL`, and line 1639's columns fit
`if(pRwObject && dist - ...`); `ScanSectorList` (+112 bytes).
