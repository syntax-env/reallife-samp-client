# arm64: a sum left in source order shows a rounding that folded away

Family: 4.7

**Symptom:** a running `size += sizeof(T) * n;` sum in an `int32` comes out on arm64 in source order (`((a + b) + c) +
d`, each `add` on its own line's row), where ours has it reassociated by rank (the terms of the last arguments
last, a select's term added at the end). The sum is evaluated in 64 bits (`size_t` products) and InstCombine first
widens the whole chain to one `i64` tree, which Reassociate then reorders.

**Try:** a rounding of the partial sum that the known bits fold away, here `size = align4bytes(size);` after the
vertex term (every term is a multiple of 4): the inlined `(x + 3) & ~3` splits the chain at InstCombine time, so
Reassociate sees short trees and keeps the order; then the rounding folds and leaves no code, no line row and no
inlined-subroutine entry. A line with no rows between two `+=` lines (ColModel.cpp 573, between 572 and 574) is the
clue. `CColModel::AllocateData` (#1808), which also rounds `offset` the same way after the vertices.
