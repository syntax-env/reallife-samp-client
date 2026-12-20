# Code/Core Fire.cpp from source, FileMgr.cpp in wip (#126, part 1)

## Done

- `Fire.cpp` builds from source; `CFireManager::Update` and `CCreepingFire::TryToStartFireAtCoors` are taken from
  the original (`config/nonmatching.csv`, both same-size).
- `FileMgr.cpp` is decompiled in `wip/` (24 of 25 functions; `ReadLine` is left, see its first comment).
- Headers: `fileMgr.h` has the whole class (with a `friend` for `OSWOpenFile`, which reads `ms_dirName`),
  `OSFile.h` the archive enum, `OS_FileGetPosition` and `OS_FileWrite`, `LIBZipFile.h` `ZIP_AddStorage`.
- `config/chunks.csv`: the 15 missing naming issues (#383–#397), created with `tools/chunks.py --naming --create`.

## Learned

- Arguments a function never reads become undefined at its call sites: `CFireManager::StartFire` ignores
  `fFireSize`, so its callers in this unit leave that stack slot (or `r3`) unwritten. The callee's body decides it;
  any value in the source compiles the same.
- `CFire::Extinguish` and `CreateFxSysForStrength` are inlined everywhere in the unit; getting one copy right
  usually fixes them all.
- The original reads `bDontCastShadowsOn` (`m_nFlags` bit 16) of the ground entity before starting a riot fire;
  odd, but that's the bit the code tests.
- New symptoms: `pool-loop-while-decrement`, `min-max-select-operand-order`, `if-else-order-changes-if-conversion`.

## Next

- `FileLoader.cpp` (#126's last unit).
- `wip/Code/Core/FileMgr.cpp`'s `ReadLine`.
