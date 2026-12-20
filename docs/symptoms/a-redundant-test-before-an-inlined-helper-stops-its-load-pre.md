# A redundant test before an inlined helper stops JumpThreading's load PRE

Family: 4.4

**Symptom:** as §4.4's `A || B || C` row: an inlined helper's or of global flags (already loaded by the caller's own
condition) comes out in another order (`(J | R) | K` against the original's `(K | J) | R`), because JumpThreading
turned one of the helper's loads into a phi (`FindAvailableLoadedValue` reached the top of its block within its 6
instructions). The DWARF has a local with a constant location (`styleScale`, constant 1) whose declaration and the
next one are several lines apart with no line rows between them.

**Try:** a test the enclosing condition already decides, in front of the call: `if (RenderState.Style == 2)
styleScale = 1.0f;` inside a block entered only when `RenderState.Style == 2`. Its load and compare are still in the
block at the first JumpThreading after inlining, which stops the scan; EarlyCSE folds them later, so the final code
has nothing of them. `CFont::PrintChar` (font.cpp, #865) matched this way on armv7 and arm64, replacing an invented
height local; an if/else, a `?:` or a switch on the style match as well, so the other arms (dead there) are unknown.
