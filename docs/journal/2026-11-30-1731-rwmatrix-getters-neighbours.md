# 2026-11-30: RenderWare row getters where only a neighbouring access was plain

**Done:** Follow-up to #2034 (after #2895, #2896 and #2897). The maintainer decided that an access gets the getter
unless its own columns show the plain spelling: another plain access in the same statement isn't evidence. This
converts the 26 accesses (22 lines, 4 units) that the earlier passes had left plain only because a neighbour was
plain. Both builds identical, `cuenums --brief` gains nothing, format clean.

- 16 were plain only because another access in the same statement was confirmed plain: `CBike::FixHandsToBars`'
  right-hand `CVector(pMatrix->pos)` reads (12), `CBike::SetupSuspensionLines` 320's second `pos.z`, and the last
  `mat.at.z` of `Quaternion.cpp`'s conditions at 16 and 25 and of its `Sqrt` at 36.
- 7 were plain only because neighbouring lines were. Range overrides in the first pass covered whole blocks, which
  contradicts the policy that neighbours aren't evidence: `CBike::FixHandsToBars` 3509/3549,
  `CustomBuildingDNPipeline.cpp` 700, `CEntity::ModifyMatrixForTreeInWind` 1222 (both arguments) and `Quaternion.cpp`
  112 (both).
- 3 had columns that fit neither spelling (`Quaternion.cpp` 119: rows 49→63, 55→49, 66→43), so they are converted
  by default and unconfirmed.

**Learned:** #2895's list of units it checked and left unchanged was too broad. `Core/Entity.cpp`,
`Maths/Quaternion.cpp` and `Pipes/MBR/CustomBuildingDNPipeline.cpp` each had accesses with no evidence of their own;
they are the ones converted here.

**Next:** nothing left in this pass. Every remaining plain `RwMatrix` row access in game code has its own columns
showing the plain spelling.
