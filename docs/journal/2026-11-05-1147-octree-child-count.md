# OctTree child count naming (#332)

Named the eight child slots and five traversal bounds with a private `COctTree::NUM_CHILDREN` enumerator. This ties the traversal bound to the array declaration. The name is ours, explicitly marked unconfirmed; the DWARF constants mentioned in the issue refer to another tree and are not reused. The color depth test and RGB shifts remain literals.

Windows NDK r15c unit verification includes both header users, OctTree.cpp and ClothesBuilder.cpp: 61/61 emitted symbols match on armv7 (20,158 bytes) and arm64 (24,716 bytes). clang-format 21 and whitespace checks pass. Full library integration is pending trusted PR CI; the PR remains draft until both comparisons pass. No nonmatching configuration changes.
