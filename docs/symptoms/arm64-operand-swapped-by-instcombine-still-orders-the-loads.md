# arm64 operand swapped by InstCombine still orders the loads

Family: 4.6

**Symptom:** a block's loads come in another order (`ldr x8, [got]` or `ldr d1, [x8]` before or after an `ldr s0` and
its `fcvt`) while the arithmetic has the same registers, on a `float` mixed with a `double`.
`CWidgetButton::Pulsate`'s `fadd d0, d1, d0`, `CWidget::ManageAlpha`'s `fmadd`.

**Try:** swap the two operands in the source, though the `fadd` seems to say they're right. InstCombine's `getComplexity`
puts a cast on the right of a commutative operation, so `float + double` and `double + float` both reach the back end
as `fadd (load double), (fpext float)`: only the order of the loads remembers what was written. `tools/lines.py --cols`
gives it: the load's column is the operand's, and `m_fPulssateTime + m_fElapsedTime` has the member at :28, the static at
:46 and the `+` at :44. armv7 can't see it.
