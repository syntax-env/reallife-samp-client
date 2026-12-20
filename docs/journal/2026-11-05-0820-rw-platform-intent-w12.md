# 2026-11-05: intent and naming for RenderWare and platform code, wave 12

**Done** (four PRs, bytes and DWARF unchanged in each)

- Bugstar, Network, HASP4 and the cd stream (#1589, #1612, #330, #1668, #307): wire formats commented, three
  original bugs in Bugstar marked (`RecvData` receives into the pointer itself, scalar `delete` of a `new[]` buffer,
  `ReadConfigData`'s leak), cdstream's sector size, image count, position layout and status codes named (ours), its
  thread priority 3 spelled `OSTP_MAX`.
- UV animation and materials (#1486, #294, #1496, #295): the chunk ids, the slot counts in `rpuvanim.h`, mesh index
  buffer length, material list growth step.
- Shader flags and osintf (#292, #1475, #1483, #293): three of `curShaderStateFlags`' bits named in `emuinternal.h`.
- RenderWare tools (part of #1494): rtdict's memory hints, rtbmp's header sizes and magic.

**Learned**

- Local defines marked "RenderWare's (not in the DWARF)" can be wrong: `rwID_STRUCT`, `rwID_TEXTURE`, `rwID_MATERIAL`
  and `rwID_MATLIST` are `RwCorePluginID` enumerators (`src/plcore/batype.h`), and the original compile units of
  rpuvanim, bamateri and bamatlst all carry that enum. Check with `llvm-dwarfdump --name=<enum> -p` and the
  `DW_AT_name` of each compile unit it lists. The memory hints (`rwMEMHINTDUR_*`, `bamemory.h`) are DWARF too.
- `curShaderStateFlags`' bits can be read off what `RQES2ShaderBuilder` emits for each (uniform and varying names).
  0x20 texture, 0x40 environment map, 0x400 fog, 0x2000/0x4000/0x8000 the three directional lights, 0x20000
  fixed-point texture coordinates (`/ 512.0`), 0x40000 projected ones (vec4), 0x1000000 reflection. These are
  **unconfirmed** and not named yet: only water (0x80000), second colour (0x100000) and texture matrix (0x2000000)
  are, in #2099.

**Next**

- Name the rest of the shader flags and `curEmulatorStateFlags` (ImplShader, EmuImmRendering, EmuLighting,
  EmuTextureUsage, RQES2ShaderBuilder): combined masks such as `0x1011a44` and `0x18807c0` need each bit's meaning
  first. The intent chunks #1480–#1482 and #1487 cover those files.
- #1494: rtanim, rtcharse, chrprint, rtpng, rtquat, rtslerp and rttilerd were only skimmed (grep for raw offsets,
  casts, gotos and literals); their keyframe pointer arithmetic is RenderWare's own style.
