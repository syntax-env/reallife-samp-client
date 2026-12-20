# Traffic-light point-light names

Part of #320, based on clean main 593cfd8a. Replaced AddLight type 0 with PLTYPE_POINTLIGHT and fog effect 1 with FOGEFF_ON in trafficlights.cpp. Both existing anonymous enum names and values are confirmed in original ARM64 DWARF (enumerators at 0x66dd80 and 0x66ddaf). No headers or types changed.

Original Windows NDK r15c checks: 14/14 emitted functions match on ARMv7 (5788 bytes) and ARM64 (6064 bytes). clang-format 21 applied; whitespace check passes. Full-library comparison pending PR CI. Other unnamed traffic-light constants remain outside this bounded change; this does not close the naming issue.
