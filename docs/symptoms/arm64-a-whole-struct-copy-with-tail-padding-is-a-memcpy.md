# arm64: a copy that includes a struct's tail padding is a memcpy

Family: 4.9

**Symptom:** on arm64 the original copies a whole struct with a `CVector` member including its tail padding (48 of
`tMissionSlotSettings`' bytes), where an assignment copies only the data size (44): clang's assignment copies the
data size of a class that isn't POD for layout, and `CVector`'s user-provided constructor makes every struct holding
one non-POD. armv7 can't tell (no tail padding there).

**Try:** check another struct assignment in the original first. `CGrassRenderer::AddTriPlant`'s
`*pDstPlant = *pSrcPlant` copies 100 of `PPTriPlant`'s 104 bytes on arm64 (a `memcpy` call of 0x64), so the
original's `CVector` structs weren't POD either and a full-size copy is a `memcpy(dst, src, sizeof(T))` in the
source (`CAudioEngine::Load`, #1955).
