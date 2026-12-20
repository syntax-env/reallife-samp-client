# An inlined parameter with a constant range was clamped in place

Family: 4.11

**Symptom:** same bytes, but `tools/dwcmp.py --inlined --loclists` shows an inline's parameter with a constant range
in the original's copies (`=0x3727c5ac(1e-05f) d2`, `d8 =0x3727c5ac(1e-05f)`) where ours has only the register or no
location at all; the inline clamps its argument (`ms_fTimeStep = timeStep > 0.00001f ? timeStep : 0.00001f;`), and
its rows differ in shape too (the original's condition row twice, then the store's, where ours has three columns).

**Try:** clamp the parameter itself and store it after: `if (timeStep <= 0.00001f) timeStep = 0.00001f;
ms_fTimeStep = timeStep;`. The `dbg.value` of the constant gives the parameter its constant range; the select is the
same. `CTimer::SetTimeStep` (Timer.h): all twelve inlined copies (ApplySpeed, ProcessCollision, Update,
UpdateVariables) got the original's location lists and row shape, same bytes on both builds (the PC 1.0 build has
this form too).
