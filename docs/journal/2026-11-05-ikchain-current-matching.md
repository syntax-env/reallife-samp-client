# IKChain matching on current main

Resumed the existing #1887 IKChain claim from clean main dfdba1c2. Preserved current named IK slots and restored the saved original source shapes: initialize offsetPos at declaration, adjust useTorso before the shared update call, and clear the missing-task offset as a whole vector within the original lexical scope. No shared headers changed.

Windows NDK r15c unit checks: 46/46 emitted function symbols match on ARM64 (7356 bytes) and ARMv7 (5640 bytes). clang-format 21 and git diff --check pass. Removed only IKChain from the ARM64 fallback list. Full-library verification is pending PR CI; unit comparison alone is not a whole-library match claim.

Original line-table/scope evidence and the earlier saved implementation are recorded in commit b908a613. The existing bTestReturnFromLookAt local location difference remains: original has no location, ours constant zero.
