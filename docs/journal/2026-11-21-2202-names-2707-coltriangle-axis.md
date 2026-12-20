# Names: #2707, ColTriangle.h's principal-axis enumerators

## Done

- `ColTriangle.h`'s principal-axis enum is now anonymous with the original's enumerators, `COLTRIANGLE_AXIS_POSX` ..
  `COLTRIANGLE_AXIS_NEGZ` (they were our `ePrincipalAxis` / `PRINCIPAL_AXIS_POS_X` .. `NEG_Z`, marked unconfirmed).
  The six stores in `ColTriangle.cpp` and the case labels in `Collision.cpp` use the new names. Both builds identical.

## Learned

- The original's DWARF has the enum anonymous at ColTriangle.h:20, in ColTriangle.cpp's compile unit only (the stores
  in `CColTrianglePlane::Set`). `tools/cuenums.py` on ColTriangle.o went from "only in the original" to 1/1 the same.
  Collision.cpp uses the names only as case labels, which put no enum in a unit's DWARF, so its enum list is unchanged.
- An anonymous enum's enumerators are in `.debug_str` but `build/dwarf-headers` doesn't name them; `grep -a -o` on
  the library finds them (#2707's method).

## Next

- Nothing left on #2707.
