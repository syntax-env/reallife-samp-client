# New symptoms

Findings for the symptom table in [decompiling.md §4](../decompiling.md#4-when-a-function-wont-match) that haven't
been folded into it yet: one file per finding, so pull requests don't all append to the same table.

- Name the file after the symptom (`swapped-float-operands.md`) and write it as a `Family:` line and two short
  paragraphs:

  ```markdown
  # Swapped float operands

  Family: 4.6

  **Symptom:** what the difference looks like.

  **Try:** what fixed it, with the function where it did.
  ```

  `Family` is required: the number of the section of [decompiling.md §4](../decompiling.md#4-when-a-function-wont-match)
  the finding belongs to (4.1 switches and case order, 4.2 conditions and branch layout, 4.3 statement and store
  order, 4.4 calls and inlining, 4.5 loops, 4.6 floats, 4.7 signedness and narrow loads, 4.8 bools and bitfields,
  4.9 registers, locals and copies, 4.10 data, sections and link order, 4.11 reading the DWARF).
- Check the table and this folder first: if a finding is already there, extend it instead.
- A maintainer runs `tools/foldsymptoms.py` now and then (past ~20 staged files, say) as one pull request: it appends
  each file as a row at the end of its family's table, lists it below and deletes it (`--dry-run` shows what it
  would do). Reordering rows by likelihood within a family stays a hand edit.

Search both: `grep -ri <word> docs/decompiling.md docs/symptoms`.

## Folded files

Older journal entries name files that were folded into §4 on 2026-10-27. Each one's text is a row of the family
below (search the table for the function it names):

| File | Section |
|---|---|
| `address-kept-in-register-after-sunk-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `adjacent-stores-merged-by-statement-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `and-condition-nested-if-test-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-condition-order-decides-outer-select.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-operand-order-sets-block-layout.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-terms-order-in-early-return.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `argument-call-picks-callee-argument.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `array-init-with-computed-element.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `bitfield-assignments-merge-order.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-set-before-neighbour-store-hoists-load.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-set-from-condition-select.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitwise-and-of-conditions.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-call-result-cmp-one.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-helper-condition-written-out.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `bool-returns-merged-into-register.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `branch-store-pair-order-merges-strd.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `byte-index-without-mask.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `call-term-first-loads-after-call.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `calls-hoisted-above-null-test.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `check-read-before-duplicated-inline.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `clamp-select-into-constant.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-tests-high-then-low-then-reselects.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-three-conditional-moves.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-to-byte-minus-one.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `clamp-two-ifs-vmax-vmin.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamped-table-index-literal-pool.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `cleanup-per-failure-tail-merged.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `common-call-args-hoisted.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `common-prefix-hoisted-above-if.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `compare-against-negated-value.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `compare-against-variable-keeps-floats.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `compare-on-constant-table-folded.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `compare-shifted-zero-vs-immediate.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `compound-assignment-in-call-argument.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `compound-assignment-loads-rhs-first.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `condition-chain-sinking.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `condition-order-reads-past-array.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `condition-retested-after-known-path.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `conditional-argument-call-per-arm.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `const-local-not-copied.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `constant-times-select-folded.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `constructor-lines-before-brace.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `copy-pair-sunk-into-one.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `count-before-branch-select.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `countdown-loop-while-decrement.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `counter-post-increment-in-compare.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `counters-incremented-in-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `debug-value-blocks-cbz.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `declaration-order-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `degree-constants-pi-3-14159.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `destructor-d1-instead-of-d2.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `divide-by-clamped-value-reciprocal-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `dwarf-locals-not-in-declaration-order.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `else-case-lines-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-chain-tests-in-reverse.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `else-if-equality-chain-reversed.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `equality-chain-unsigned-range-check.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `escaped-local-keeps-dead-stores.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `escaped-local-reloaded-vs-forwarded-member.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `explicit-null-in-else-materialises-zero.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `explicit-zero-case-first-in-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `extab-order-from-global-definition-position.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `failure-checks-merged-via-status.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `fcmp-form-changes-if-conversion.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `file-line-macro-arguments.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `file-static-stores-dropped-without-reader.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `file-static-vs-function-static.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `flag-compared-to-false-block-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-or-loop-variable-declaration-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `flag-select-constant-polarity.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-test-before-pointer-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `float-constant-off-by-one-ulp.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-constant-pair-table-load.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-copied-in-one-arm-integer-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `float-literal-in-double-compare.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-pair-assigned-through-core-registers.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-popped-through-core-register.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-return-integer-load-separate-returns.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-select-vmin-declaration-order.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `float-test-first-keeps-repeated-int-tests.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `float-to-byte-signed-convert.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `frame-larger-function-scope-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `function-placed-by-removed-call.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `global-counter-increments-per-element.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `helper-inlined-twice-instead-of-tail-called.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `hoisted-case-products.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `if-chain-stores-sunk-with-switch-tail.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `if-else-order-changes-if-conversion.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `index-switch-explicit-default.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `inline-bool-helper-if-return-true.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-helper-also-out-of-line.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-or-helper-teq.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inlined-bool-helper-speculated-in-one-caller.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `integer-clamp-ternary-before-convert.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `list-walk-load-at-loop-top.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `literal-vector-argument-keeps-constants.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `load-before-null-check.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `load-before-store-blocks-phi-of-loads.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loads-hoisted-above-branch-by-earlier-statement.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `local-array-gets-a-symbol.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `local-bool-hoists-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `long-function-follow-dwarf-locals.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `loop-bound-test-first-keeps-load-at-top.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-carried-load-same-address-expression.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-compare-follows-inlined-subtraction.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-constants-register-order.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-unsigned-bls.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-ended-by-counter-assignment.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-exit-by-counter.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-invariant-added-at-use.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-invariant-attributed-to-earlier-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `loop-invariant-size-reloaded-after-guard.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-pointers-not-shared-index.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-pop-rotated-do-while.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-reloads-pool-pointer.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `macro-operand-order-literal-pool.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `member-read-first-then-conditional-overwrite.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `member-vector-copy-before-switch.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `memcpy-alignment-from-pointer-type.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `memset-struct-local-phi-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-constant-table-alignment.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `merged-stores-out-of-source-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `min-max-of-loads-selects-index.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `min-max-select-operand-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `min-of-three-pointer-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `missing-static-initializer.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `mode-test-before-null-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `model-index-load-width.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `multiply-by-constant-reciprocal.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `named-local-for-call-result.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `nearest-search-tracking-pointer-blocks-vmin.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `negative-case-first-compares-minus-one.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `negative-literal-keeps-division.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `next-index-bound-layout.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-store-after-delete-skipped.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-test-first-for-fallthrough.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `one-loop-two-dwarf-scopes.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `or-of-equalities-operand-order-threads-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-of-equalities-select-use-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `or-operand-order-load-width.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `packed-colour-or-order-reversed.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `parameter-stored-not-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `per-arm-call-not-sunk.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `piece-weak-copies-of-header-virtuals.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `pointer-fields-reloaded-after-store.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pointer-reloaded-from-member-before-call.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pool-loop-while-decrement.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pool-pointer-reloaded-each-iteration.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `range-tests-or-without-branches.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `repeated-block-merged-when-identical.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `repeated-expression-not-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `return-in-inner-loop-ends-outer-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `return-local-reloaded-on-some-paths.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `row-pointer-blocks-address-pre.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `same-call-in-both-arms-keeps-two-inlined-copies.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `same-compare-hoisted-from-both-arms.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `same-stores-both-arms-sunk-into-phi.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `search-loop-bound-tested-second.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-loop-returns-constant-after.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-loop-then-test-index.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-loop-unrolled-test-element-first.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `select-from-if-else-pair.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `separate-ifs-keep-load.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `shared-return-blocks-from-break.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `shared-return-true-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `shared-tail-sunk-same-loop-variable.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `signed-byte-switch-ldrsb.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `signed-index-test-early-return.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `skip-loop-equality-counter.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `sprintf-selected-literal.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `stack-local-offset-aggregate-init.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `statement-after-shared-tail-blocks-merge.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `stored-argument-instead-of-constant.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `string-address-adr-vs-rodata.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `strlen-memcpy-for-string-copy.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `struct-read-ldrd-vs-two-loads.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `sum-operand-order-call-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `switch-case-leaves-result-unset.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-order-block-layout.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-order-sets-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-peeled-after-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-zero-break-pool-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-cases-one-bit-apart-orr.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-dead-compare-before-branch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-returning-strings-case-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-shared-tail-except-some-cases.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-table-in-constant-island.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `table-index-mask-then-shift.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `tail-recursion-loop-reloads-counter.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `temporaries-stack-order-named-locals.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `tree-walk-do-while.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `two-compares-folded-into-range.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `two-compares-merged-it-ne.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `unpaired-stores-packed-struct.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `unsigned-test-greater-than-zero.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `unused-this-passed-as-undef.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `vanished-call-still-places-function.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `vector-copied-in-integer-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-copy-three-word-ldm.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-difference-local-loads-before-call.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-local-filled-member-by-member.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-loop-read-scalar-remainder.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `vector-stores-neighbour-statement.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `weak-copies-out-of-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `while-loadline-loop-block-placement.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `wrong-callee-masked.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `zero-on-one-path-initialise-at-declaration.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `zero-stores-merged-where-original-interleaves.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `a-constant-live-into-a-later-loop-reorders-greedy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `abs-before-square-kept.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `abs-macro-keeps-and-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `abs-macro-keeps-sign-tests.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `accessor-gep-keeps-a-reload.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `accumulators-swapped-read-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `address-kept-across-opaque-calls-means-a-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `address-taken-locals-at-function-scope.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `and-chain-order-sets-select-polarity.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-chain-register-test-hoisted-above-a-load-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-chain-second-test-evaluated-first-with-a-repeated-subexpression.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-chain-split-over-nested-ifs.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-chain-term-order-decides-which-tests-merge.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-chain-written-as-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-column-on-the-operand-tested-first.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `and-merged-when-the-second-test-was-loaded-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-operand-order-decides-jump-threading.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-operand-order-decides-threading-of-a-later-bool-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-operand-order-lets-a-shared-load-hoist.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-operand-order-sets-branch-weights-for-regalloc.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-order-from-the-load-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-term-order-changes-only-block-frequencies.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-terms-merged-and-split-test-the-second-term-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `ands-and-hoisted-index-from-a-test-written-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `argument-left-unset-at-a-call.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `argument-passed-to-a-callee-that-never-reads-it.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `argument-test-moved-ahead-in-an-and-chain.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `array-element-order-from-inlined-call-lines.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `assigned-local-that-looks-unused-adds-a-phi.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `assigned-vector-copy-keeps-its-loads-in-place.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `base-destructor-moved-to-the-end-by-an-inline-derived-one.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `best-index-stored-from-an-unrelated-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `big-switch-tail-merge-threshold-and-case-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `bit-test-chain-out-of-line-from-successor-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bitcast-phi-chain-lowers-call-arg-pressure.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `bitfield-bool-copied-through-a-select.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-byte-reloaded-past-the-memdep-scan-limit.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-first-in-and-tested-second-with-a-halfword-load.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-read-vs-getter-flips-an-or-clamp-select.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-reread-instead-of-repeated-call.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `bitfield-rmw-lines-bracket-the-statements.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `bitfield-set-by-if-else.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-test-widened-as-a-middle-and-operand.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bitfield-tests-merged-across-and-chain.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bitwise-and-condition-is-one-branch-for-probabilities.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bitwise-and-split-back-by-codegenprepare.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `block-local-copy-sinks-flag-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `block-placement-tie-from-integer-frequencies.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `body-in-an-if-instead-of-an-early-return.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-call-cmp-one-or-cbz.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-call-compared-with-false-merges-tests.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-call-test-polarity.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-flag-and-pointer-test-order-keeps-two-branches.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-flag-default-from-its-first-const-location.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `bool-flag-set-beside-a-choice-threads-a-case-on-its-own-bit-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-function-nested-blocks-one-return-false.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-function-shared-return-true-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-getter-bitwise-and-with-a-float-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-local-compared-with-false.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-local-first-in-and-chains-splits-them-at-isel.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-local-of-an-eq-chain-retested-as-bit-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-local-phis-sliced-to-i1-lose-an-orn.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-member-not-equal-true-tests-cmp-1.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-or-accumulator-from-a-cpp-bool.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-phi-from-a-retested-condition.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-phi-threaded-unless-anded-with-a-pointer-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-phi-web-sliced-from-a-later-merge.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-set-from-another-bool-before-an-if.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-set-on-one-path-tested-with-lsls.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-test-polarity-follows-ir-block-order.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-test-polarity-from-cleanup-scopes.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `brace-initialised-vector-copies-with-ldm.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `branch-common-product-hoisted-before-instcombine.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `branch-past-a-store-puts-it-in-the-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `branch-results-merged-into-one-set-of-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `branch-to-a-function-of-the-same-unit.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `bss-arrays-on-64-byte-boundaries.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `byte-and-with-uxtb-means-a-merged-and.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `byte-decrement-adds-0xff.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `byte-loaded-sign-extending-instead-of-sxtb.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `c-linkage-only-the-relink-catches.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `call-argument-left-in-r0-by-an-earlier-test.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `call-as-last-operand-of-and-tests-cmp-1.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `call-before-branch-hoisted-from-both-arms.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `call-before-loop-test-hoisted-from-body-and-exit.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `call-first-in-each-and-keeps-a-repeated-compare.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `call-not-inlined-when-argument-is-a-variable.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `call-on-a-deep-path-keeping-the-else-line-is-a-goto.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `call-outside-a-null-test-it-belongs-in.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `call-reached-from-both-arms-of-an-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `call-result-tested-in-both-arms.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `call-without-a-line-is-tail-merged-copies.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `callee-placed-by-a-call-in-folded-code.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `caller-test-folded-into-inlined-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `calls-differing-in-two-arguments-stay-separate-and-inline.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `case-body-written-twice-tail-merged-after-placement.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-hoisted-before-jump-table-is-the-first-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-label-to-default-reorders-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-order-decides-if-conversion-through-early-tail-merge.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-order-decides-which-argument-is-spilled.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-out-of-line-order-needs-an-empty-label.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `cbz-blocked-by-a-dangling-dbg-value.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `cbz-blocked-by-a-dbg-value.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `cbz-blocked-by-a-trailing-constant-dbg-value.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `cbz-out-of-range-from-a-far-join-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `chained-assignment-in-an-early-return-merges-with-the-end-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `chained-assignment-store-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `chained-zero-assignment-reloads-the-first-vector.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `cheap-compare-order-in-and-chains.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `check-repeated-in-both-branches-has-no-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `clamp-compare-folded-when-few-blocks-follow.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-if-not-cmaths-min.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-macro-selects-from-non-const-statics.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-max-of-min-macro-gives-flag-selects.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamp-placed-by-the-line-table.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `clamp-then-zero-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `clamp-to-a-locals-default-has-no-constant-location.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `clamped-value-tested-with-equality-threads.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `clamps-on-a-scalarised-local-leave-no-lines.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `cleanup-call-after-the-error-blocks-is-a-goto.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `clear-then-test-flag-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `clone-argument-evaluated-before-base-constructor.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `clump-reloaded-after-call-means-if-else.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `cmp-1-when-the-true-successor-is-the-next-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `cmp-beq-instead-of-cbz-from-a-debug-value.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `cmp-bne-from-locals-declared-after-an-inner-loop.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `coerce-temporary-phis-last-argument-first.md` (superseded by `coerce-temporary-phis-follow-the-quick-path-count.md`) | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `colour-macro-masks-the-original-lacks.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `columns-of-space-aligned-operators.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `columns-that-dont-fit-are-unspaced-operators.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `combined-expression-temporaries-shift-the-frame.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `comment-line-test-after-the-loop-body.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `common-stores-hoisted-above-the-test.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `commuted-multiply-branch-damping.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `compare-chain-order-from-merged-identical-arms.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `compare-columns-give-condition-operand-order.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `compare-constant-off-by-one-from-block-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `compare-flag-calls-per-branch-tail-merge-across-cases.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `compare-with-phi-second-is-not-threaded.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `compares-selected-from-an-if-else-constant.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `compound-add-operand-order.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `condition-grouped-wrong-way.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `conditional-bitfield-set-reads-64-bits.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `conditional-member-load-select-of-addresses.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `conditional-member-read-separate-stages.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `const-false-local-is-not-the-test.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `const-local-array-becomes-a-local-symbol.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `const-local-initialised-then-flipped.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `const-value-locals-enable-slp.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-argument-defers-inner-inlining.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `constant-compare-first-in-an-if-converted-and-places-the-epilogue.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `constant-copy-not-tail-merged-into-the-join.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `constant-first-multiply-orders-lsr-iv-increments.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `constant-local-whose-assignment-folded-into-a-select.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-locations-name-the-assigned-variable.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-locations-tell-case-and-branch-order.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-members-in-the-init-list.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `constant-register-standing-in-for-a-variable.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `constant-stores-merged-before-a-shared-loop.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `constant-stores-per-arm-reorder-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `constant-ternary-argument-not-inlined.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `constructor-body-assignments-and-inlined-copies.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `constructor-call-missing-an-argument.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `constructor-called-not-inlined.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `constructor-fields-zeroed-in-the-body.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `constructor-lines-indented-like-init-list.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `constructor-member-in-the-body-moves-the-merged-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `conversion-in-both-calls-keeps-a-phi-block-threadable.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `copy-loop-memcpy-and-outer-unroll.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `copy-loop-that-never-advances-is-an-original-bug.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `copy-with-all-loads-before-stores-is-memmove.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `count-plus-one-test-keeps-a-flag-test-on-its-own-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `count-test-repeated-in-both-conditions.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `countdown-loop-decrement-first-in-body.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `counted-loop-without-entry-guard.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `cse-condition-line-from-an-assignment.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `damping-written-in-each-early-exit.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `dangling-argument-dbg-value-separates-cmp-from-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `dbg-value-dropped-after-a-tail-call.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `dead-counter-at-the-end-of-a-loaders-status-branch.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `dead-counter-placement-moves-preheader.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `dead-counter-splits-loop-duplicates-latch.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `dead-min-max-tracking-sets-if-conversion.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `dead-outer-scope-local-copy-keeps-its-address-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `dead-stores-to-const-locals-reorder-loop-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `declaration-in-if-condition-keeps-return-zext.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `declaration-line-places-a-computation.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `declaration-order-sets-loop-phi-copies.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `declaration-order-sets-loop-rotation.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `declaration-order-unmerges-switch-case-tails.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `declared-only-virtual-delays-base-inlines.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `default-case-test-moved-after-the-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `default-then-override-keeps-an-ite-pair.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `destructors-duplicated-per-exit-of-a-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `direct-call-in-destructor-moves-function-up.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `discarded-new-task-returns-null.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `do-while-branch-on-the-closing-brace.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `dot-product-before-the-test-sinks-into-its-arm.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `doubled-term-first-in-a-colour-mix.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `dwarf-const-local-can-hold-dropped-values.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `dwarf-local-order-shows-initialisations.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `early-exits-return-another-value.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-return-folded-into-an-and-chain-loses-a-reused-load.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-return-gets-an-inlined-call-if-converted.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-return-keeps-a-separate-false-exit.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-return-of-the-subtask-is-a-flag-set-then-tested.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-returns-share-the-exit-when-one-condition.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `element-copy-loop-keeps-select-nesting-and-first-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `else-after-a-returning-if-moves-the-loop-latch.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `else-block-lines-before-the-then-block-mean-an-inverted-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-branches-instead-of-a-default-share-a-multiply.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `else-if-and-conditions-from-columns.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-arm-order-sinks-or-tail-merges-a-shared-tail.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `else-if-arm-order-unmerges-a-duplicated-store.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-arms-common-store-sunk-into-one-block.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `else-if-chain-flag-test-first-from-a-reused-and.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-chain-order-sets-the-sunk-store.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `else-if-constant-chain-branches-or-selects.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-from-a-condition-shifted-five-columns.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-from-a-skipped-null-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-retest-not-threaded-reads-another-object.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `else-if-store-instead-of-a-nested-if.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `else-if-with-the-shared-call-in-both-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `empty-case-label-sets-spill-choices.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `empty-case-zero-orders-the-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `empty-cases-reorder-switch-blocks.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `empty-default-keeps-per-case-stores.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `empty-if-before-else-if-keeps-a-reload.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `empty-loop-kept-by-a-test-indvars-folds.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `empty-stubs-distort-callers.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `epilogue-on-a-statement-line-means-one-return.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `equal-valued-arguments-decide-call-merging.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `equal-variable-in-a-guarded-block-sets-the-lsr-base.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `error-call-shared-when-it-takes-the-same-arguments.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `extra-spill-from-a-global-read-in-a-nested-loop.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `fallback-lookups-as-sequential-ifs.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `fence-read-before-a-local-shares-its-slot.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `field-loads-at-their-use-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `file-static-folded-in-a-partial-draft.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `first-branch-jumps-into-the-next-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `first-test-successor-order-from-fcmp-canonicalisation.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-compared-with-1-before-inlined-or-chain.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-computed-then-tested-in-its-own-if.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-default-before-a-switch-or-set-in-each-case.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `flag-first-loop-condition-keeps-the-flag-or.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `flag-guarded-test-leaves-a-flag-compare.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-local-declared-where-its-location-list-starts.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `flag-local-set-in-both-branches.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `flag-location-lists-show-assignments-folded-away.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `flag-or-on-a-known-zero-is-a-plain-store.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-ored-into-a-test-needs-a-deleted-loop.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-pair-stored-as-halfword-per-case.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `flag-raised-by-if-becomes-an-orr.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-select-polarity-from-if-else-statements.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-set-by-if-instead-of-assigned-compare.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-set-clear-order-decides-branch-merge.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `flag-switch-case-order-moves-register-allocation.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `flag-test-and-order-keeps-word-ands.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `flag-test-order-swapped-by-the-merged-and.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-test-spelled-as-two-tests-escapes-earlycse.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flag-tested-with-cmp-1-is-an-int.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `flags-always-set-together-each-guard-one-term.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `float-add-operands-after-sinking.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-argument-load-carries-the-calls-column.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `float-constant-folded-in-the-other-precision.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-constant-from-a-constant-product.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-constant-from-a-folded-difference.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-conversion-both-signed-and-unsigned.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-in-a-core-register-from-a-whole-vector-copy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `float-multiply-operands-ordered-by-reassociate.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-multiply-operands-ranked-by-reassociate.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-not-test-places-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `float-result-local-initialised-to-zero.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `float-result-stored-as-int-param-keeps-integer-phi.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `float-sign-bit-as-an-index.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `float-swaps-as-integer-selects-from-integer-copies.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `fmul-operand-order-from-load-ranks.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `folded-call-still-sets-layout.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `folded-null-test-keeps-removal-per-arm.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `folded-trig-constants-show-the-angle.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `for-loop-instead-of-postincrement-while.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `found-action-inside-the-search-loop-sets-unrolled-compare-polarity.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `found-value-plus-one-before-the-loop-increment.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `free-slot-search-stores-without-a-found-test.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `function-order-from-a-no-code-reference.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `function-static-tuning-values-keep-clamps-as-branches.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `generated-name-suffix-counts-string-literals.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `getat-null-check-kept-unless-an-inline-setter-follows.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `getmodelindex-or-member-sets-ldrsh.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `getter-call-keeps-a-diamond-select-free.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `getter-folded-into-a-bool-initialiser.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `getter-in-a-copy-decides-which-gep-survives.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `getter-read-per-test-instead-of-a-local-copy.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `global-before-header-statics.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `global-definition-order-from-the-cu-variable-dies.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `global-reloaded-after-a-call-between-its-assignments.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `global-reloaded-for-shared-tail-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `got-load-count-is-the-mention-count.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `got-load-order-hidden-from-funcdiff.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `got-pool-entries-swapped-only-make-sees.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `got-reload-between-calls-means-else.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `got-reload-per-unrolled-copy-is-a-load-through-a-pointer.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `guard-before-null-test-preserves-returned-pointer.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `gvn-pre-phi-rewritten-to-the-compared-constant.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `halving-compare-folded-with-a-divide.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `header-inline-statement-order-from-its-lines.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `helper-called-before-definition-moves-it.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `helper-inlined-because-too-small.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `hit-returns-false-keeps-zero-across-the-call.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `hoisted-field-address-from-gvn-pre.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `hoisted-select-needs-an-unfoldable-nested-select.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `host-qsort-order-changes-phi-uses.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `identical-blocks-on-two-statics-swapped.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `identical-call-in-both-arms-keeps-stores-apart.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `identical-case-bodies-keep-separate-compares.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `identical-cases-tail-merged.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `identity-matrix-flags-minus-one-is-the-rw-macro.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `if-chain-folds-dead-compare-switch-keeps-it.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `if-clamp-becomes-vmin-at-the-condition-column.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `if-condition-last-leaf-at-the-condition-start.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `if-converted-store-needs-ir-block-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-else-arms-merged-into-a-select-ranks-low.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `if-else-assignments-instead-of-a-ternary-argument.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `if-else-blocks-swapped.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-else-last-stores-sunk-into-an-indexed-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `if-else-order-from-an-inlined-call-line.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-order-from-inlined-call-lines.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-row-before-a-loop-ends-a-case.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `if-set-bool-instead-of-or-assignment-moves-a-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-without-space-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `in-world-and-test-keeps-or-of-sign-tests.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `index-adjusted-in-place.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `index-count-written-as-points-minus-two-times-three.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `index-written-as-count-minus-countdown.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `initialised-switch-result-instead-of-default-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `inline-bool-call-first-in-an-or-gives-ands.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `inline-bool-helper-return-shape-splits-an-address.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-cost-at-the-threshold-from-a-merged-call.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-definition-place-orders-its-callees.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `inline-getter-called-with-the-constant.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-helper-returns-the-adjusted-value.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inline-locals-without-location-not-listed.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inline-range-shows-callers-own-test.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inlined-bool-member-returned-through-an-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `inlined-call-line-below-the-declaration.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inlined-call-line-orders-a-setter-among-flag-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inlined-call-line-pins-a-condition.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-call-lines-reorder-unrelated-statements.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inlined-call-site-line-places-the-call.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-callee-declaration-order-sets-caller-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `inlined-copy-increment-order-from-a-pointer-and-count-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `inlined-copy-store-order-differs-from-out-of-line.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inlined-function-locals-are-abstract-only.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-helper-local-changes-caller-registers.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-helper-local-holds-the-final-value.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inlined-helper-returning-inside-its-branch-lets-gvn-pre-a-load.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `inlined-loop-iv-from-a-const-start-index.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `inlined-operator-names-give-vector-scale-order.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-setter-stores-in-reverse-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inlined-switch-table-lost-to-jump-threading.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `inner-loop-argument-read-from-the-outer-loops-element.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `instruction-above-earlier-lines-from-the-post-ra-scheduler.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `int-abs-macro-cmp-zero-rsblt.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `int-min-max-argument-order.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `int-ternary-negates-a-bool-local.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `int16-compare-chain-loads-unsigned.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `int16-conversion-folds-to-sxth-when-inlined.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `int16-loop-counter-tested-in-the-loop-condition-is-widened.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `int32-copies-of-a-vector-into-script-params.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `int8-switch-loaded-with-ldrb.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `interval-size-tie-broken-by-another-loops-shape.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `jboolean-result-stored-raw.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `jump-table-case-blocks-by-weight.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `jump-table-case-with-the-default-target.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `jump-table-entry-shows-the-case-value.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `jump-table-needs-five-case-clusters.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `jump-table-targets-show-extra-case-tests.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `jump-threading-flips-phi-order-per-step.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `jumpthreading-load-pre-scan-limit.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `last-pass-after-continue-merges-the-loop-test.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `latch-copy-left-by-the-coalescer-block-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `lerp-operand-order-decides-what-simplifycfg-hoists.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `lerp-written-delta-first.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `licm-hoist-order-shows-a-statements-nesting.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `line-columns-give-nesting-depth.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `line-zero-call-after-a-branch-is-the-other-branchs-too.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `list-walk-advance-in-the-while-condition.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `literal-pool-word-differs-wrong-float-constant.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `load-first-and-keeps-a-repeated-range-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `load-hoisted-above-a-test-from-the-or-operand-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `load-on-its-own-line-before-a-declaration-is-a-function-scope-local.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `load-scheduled-before-a-libm-call-is-a-local-read-first.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `load-sunk-into-a-merge-from-different-objects.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `local-array-brace-initialised.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `local-assignment-last-in-a-branch-stops-early-sinking.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `local-copy-after-a-call-is-reloaded.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `local-declared-before-an-if-flips-the-compare.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `local-on-an-inlined-calls-line-holds-its-result.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `local-read-in-one-arm-has-no-location.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `local-vector-on-stack-through-a-conditional-lvalue.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `local-without-an-initial-constant-range-is-uninitialised.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `location-list-shapes-compared-for-every-local.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `lookup-table-hole-takes-the-first-case-value.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `lookup-table-order-follows-the-last-copy.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `loop-at-function-depth-is-a-goto.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-bound-folded-from-a-decremented-local.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-bound-from-another-array-with-the-same-count.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `loop-bound-local-from-an-inline-getter-keeps-the-header.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-carried-local-overwritten-in-one-path.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `loop-condition-bitwise-and-keeps-retest.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-condition-order-sets-rotation-and-inlining.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-condition-order-sets-threading.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-const-in-the-dwarf-is-a-countdown.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-declared-at-block-top-sinks-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `loop-counter-declared-before-its-for.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-declared-before-the-for.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-with-a-register-location-means-bumped-pointers.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-header-phi-order-follows-declaration-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `loop-header-phi-order-swaps-two-movs.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-increment-after-the-load.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-index-modulo-reattaches-uses-after-rotation.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-index-used-after-the-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-invariant-clamp-in-loop-condition.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-invariant-loads-hoisted-when-used-before-the-first-exit.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `loop-invariant-statement-inside-the-loop-has-line-0.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-line-with-advance-and-decrement-columns.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-local-reset-each-iteration.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `loop-surviving-gvn-folds-next-loop-guard.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-test-count-first-with-bitwise-and.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-variable-returned-after-the-loop-changes-lsr.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `lower-bound-clamp-without-vmax.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `lsr-base-register-from-use-list-order.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `lsr-formulae-from-index-grouping.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `max-macro-constant-first-branch-direction.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `max-macro-in-a-denominator-commutes-a-later-multiply.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `max-macro-or-if-assignment-sets-vmax-operands.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `max-min-macro-clamp-repeats-a-compare.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `mem2reg-phi-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `member-address-kept-on-the-stack-from-the-first-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `member-built-in-a-local-vector-stored-late.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `member-gep-merged-onto-loop-index-blocks-its-sink.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `member-loaded-before-operator-new.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `member-loaded-before-the-first-and-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `member-reloaded-after-call-operand-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `member-test-nested-first-keeps-its-address-in-a-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `memclr4-instead-of-memclr.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `memcpy-reloads-fields-integer-pointer-arithmetic.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `merge-phi-order-from-late-store-sinking.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `merged-byte-store-scheduled-at-the-later-assignment.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-calls-select-order-from-negated-if.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `merged-condition-term-order-swaps-the-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `merged-flag-tests-split-by-an-assignment.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `merged-member-stores-order-from-the-line-table.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-store-at-line-0-means-early-returns.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `merged-stores-order-follows-the-last-statement.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-switch-store-read-per-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `merged-tail-goes-to-the-fall-through-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `merged-tail-with-a-load-in-each-branch.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `min-from-a-max-equality-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `min-macro-ternary-keeps-if-else-arms-apart.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `min-max-constant-first-gives-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `min-max-macro-select-or-vmin.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `min-max-pair-selects-values.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `min-of-three-picked-by-address.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `missing-statement-behind-a-tail-merged-call.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `model-tests-reload-the-object-where-the-original-keeps-a-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `multiplier-constant-with-the-shift-folded-in.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `multiply-by-a-ternary-in-one-expression.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `multiply-in-a-later-block-is-the-second-operand.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `multiply-order-from-reassociate-ranks.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `near-miss-is-a-wrong-branch-target.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `near-path-threaded-past-a-shared-retest.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `negated-abs-folded-into-a-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-and-chain-or-de-morgan.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `negated-bool-local-tested-second.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `negated-clamp-keeps-a-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-flag-test-reuses-an-earlier-compare.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `negated-local-folded-commutes-its-users.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-multiplier-from-columns.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-product-first-lets-a-call-hoist.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `negated-product-not-negated-factor.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-scalar-times-vector-commutes-its-vmuls.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negative-constant-multiply-reassociated-into-a-subtract.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negative-divisor-kept-only-when-added.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negative-test-gives-cmp-minus-one-ble.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `nested-if-instead-of-and-keeps-constant-in-memory.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `nested-inline-getter-blocks-cbz.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `nested-loop-counters-swap-roles.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `nested-search-tests-the-previous-loops-bound.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `new-argument-computed-before-allocation.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `new-array-with-int-size-adds-a-check.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `new-hoisted-above-both-arms-after-the-test.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `no-dwarf-from-the-tools-but-the-definition-has-locals.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `node-address-copied-whole-on-one-path.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `non-const-file-scope-constants.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `non-void-function-without-a-return-has-no-code.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `noop-labels-at-switch-end-block-the-last-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `not-equal-loop-bound-skips-lftr.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `not-float-for-zero-test-branch-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `not-null-and-not-null-shares-an-earlier-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `not-operand-or-guard-if-converted.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `not-pointer-instead-of-eq-null-for-threading.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `not-variable-gives-a-register-select.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `not-written-as-equals-false-keeps-a-separate-return.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `null-branch-first-gives-own-return-copies.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-case-position-decides-which-store-tails-merge.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `null-check-join-from-nested-if-blocks.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-dbg-value-resolved-at-a-later-null-store.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `null-edge-reuses-tested-pointer.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-initialiser-on-a-local-whose-other-store-is-dead.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `null-initialiser-on-an-unrelated-local-reorders-loop-phis.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `null-pair-test-written-with-not.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-test-polarity-moves-hoisted-float-constants.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `null-test-repeated-means-separate-ifs.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-test-select-operand-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `null-test-threaded-past-only-with-a-block-between-call-and-dereference.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `old-value-after-a-break-is-an-undone-update.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `one-arm-in-the-other-operand-order-stays-out-of-the-sink.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `one-call-per-case-tail-merged.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `one-local-assigned-per-arm-keeps-the-tail-call-branchy.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `one-store-short-from-a-tail-merge-into-the-exit-predecessor.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `operand-temporary-was-the-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `or-chain-last-compare-outside-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `or-chain-order-from-operator-columns.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-chain-order-keeps-range-check-apart.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-chain-precheck-folded-into-the-next-table.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `or-chain-term-shares-the-true-block.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `or-chain-with-bool-tests-the-bool-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-condition-branch-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `or-condition-operand-order-sets-literal-pool-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `or-of-fp-compares-reordered-by-merge-and-split.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-of-two-states-around-a-max-keeps-a-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-of-type-tests-keeps-only-the-first-accessor.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `or-short-circuit-flag-load-phi-from-jump-threading.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `other-operand-of-an-equality-read-later.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `out-of-line-two-test-block-is-one-and-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `out-parameter-phi-starts-from-an-argument.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `outputs-advanced-in-the-for-increment.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pads-array-instead-of-getpad.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `pair-test-orr-means-negated-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `pairwise-loop-split-into-nested-loops.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `parameter-kept-in-a-register-means-a-use-of-the-merged-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `parenthesised-subtraction-keeps-its-addend.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `partly-hoisted-invariant-loads-from-a-while-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `path-reaches-a-test-the-source-skips.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `per-branch-member-stores-merge-without-a-row.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `permuter-order-stood-in-for-dwarf-locals.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `phi-order-from-a-later-sroa-batch.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `phi-order-sets-a-reassociate-rank.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `phi-value-from-a-case-block-local.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `pixel-index-reloaded-after-byte-stores.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pixel-pointer-copies-walked-in-the-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-arrays-walked-with-increments-at-the-loop-end.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-compare-cast-sets-cmp-operand-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pointer-increment-left-for-a-switch-default.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `pointer-local-without-location-bumped-in-a-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-local-without-location-is-not-the-iv.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-lookup-table-order-shows-the-case-mapping.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `pointer-offset-arithmetic-raises-inline-cost.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `pointer-retested-through-its-bool-flag.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `pointer-test-first-in-and-chain-sets-block-layout.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `pool-getat-slot-local-blocks-flag-hoist.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `pool-order-from-an-inlined-switch-helper.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `pool-reference-local-changes-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pool-size-cached-in-an-existing-local.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pop-lr-bx-lr-nested-if-body.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `position-copied-to-a-temporary-before-a-call.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `position-loaded-twice-means-two-calls.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `preheader-constants-order-from-one-line-declaration.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `prologue-before-early-exit-from-split-final-calls.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `push-pop-stack-pointer-starts-at-element-one.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `qualified-call-places-the-callee.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `range-check-as-early-return-not-wrapping-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `range-check-skipping-to-function-tail.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `range-test-folded-against-else-if-chain.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `range-test-polarity-from-outer-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `re-store-of-a-just-stored-value-dies-before-gvn.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `recomputed-dot-keeps-a-pointer-test-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `record-block-tail-merged-means-and-in-else-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `redundant-and-operand-shows-as-the-and-column.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `redundant-mask-decides-vector-width.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `redundant-null-test-keeps-a-reload.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `redundant-select-after-branch-before-counting-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `reference-macro-call-on-the-statement-column.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `reference-to-an-array-entry-moves-the-lsr-base.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `register-near-miss-from-a-missing-operation.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `register-only-difference-from-use-list-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `register-swap-from-tail-merged-copies.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `registers-swapped-by-declaration-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `reload-after-a-switch-merge-not-threaded-before-gvn.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `reload-without-a-row-is-gvn-pre-into-a-deleted-loops-preheader.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `removed-noop-cases-reorder-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `removed-switch-case-reorders-the-literal-pool.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `repeated-accessor-read-before-the-call-in-its-expression.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `repeated-null-test-cse-into-a-flag.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `repeated-test-is-on-another-object.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `repeated-test-nested-in-the-first-ones-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `reset-written-after-the-if-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `ret-with-a-mid-function-line-is-a-folded-dead-condition.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `return-block-after-a-later-switchs-first-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `return-block-placed-elsewhere-check-the-condition-polarity.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `return-constants-kept-in-a-register.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `return-of-two-typed-tests-on-one-line.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `return-zero-set-after-a-call-from-a-scope-end.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `returning-arm-lets-early-sinking-merge-calls.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `reversed-and-operands-keep-a-null-test-unthreaded.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `rotated-loop-phi-order-from-the-walk-variables-roles.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `rotated-quad-corners-passed-in-z-order.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `rule-list-parsed-with-postincrement-reads.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `same-line-declaration-order-sets-merge-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `save-size-from-sizeof-not-the-saved-local.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `script-handler-return-preset-shows-the-default.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `script-params-read-into-locals-before-an-inline.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `search-best-pointer-reset-before-the-search.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `search-index-written-as-block-count-times-stride.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-loop-tests-the-slot-before-the-bound-stays-unrotated.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-result-reloaded-at-one-return-is-a-goto.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `search-returning-its-bound-keeps-the-callers-test.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `second-counter-zero-extended-per-block.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `second-test-nested-in-the-first-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `second-trivial-return-stops-call-sinking.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `select-before-call-is-an-earlier-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `select-chain-from-an-else-if-case-table.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `select-chain-from-or-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `select-of-two-constants-kept-by-a-call-in-both-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `separate-ifs-keep-per-case-adds.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `serialize-member-loaded-after-the-fence.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `setter-on-a-default-constructed-local.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `setter-order-swaps-registers-and-case-blocks.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `shared-call-tail-location-tells-merge-from-same-statement.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `shared-final-return-keeps-cleanup-switch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `shared-function-scope-locals-swapped-between-cases.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `shared-load-hoisted-when-first-in-both-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `shift-after-a-division-is-one-division.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `shifted-compare-is-ult-a-multiple.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `sign-bit-test-of-a-uint16-negated.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `sign-select-per-case-raises-inline-cost.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `sign-test-polarity-from-code-nested-in-the-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `signed-load-means-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `single-return-ternary-for-a-reference.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `sink-common-off-confirms-a-sink.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `sinking-needs-one-conditional-arc-into-the-join.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `slot-search-loop-with-break.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `slot-search-tests-the-slot-before-the-bound.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `small-switch-compares-in-reverse-case-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `speculated-compare-reassociated-earlier.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `split-and-branch-column-is-the-folded-ands-column.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `squared-difference-reuses-the-variable.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `stack-slots-shared-by-same-line-declaration-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `stack-slots-shared-with-inlined-callee.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `statement-before-a-local-arrays-declaration.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `statement-depth-from-non-if-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `statement-outside-its-block-runs-on-the-skip-path.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `statement-two-arms-share-goes-last.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `static-bool-shrunk-to-an-inverted-flag.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `static-initialiser-member-order-from-the-initialiser-list.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `static-int-shrunk-to-bool-keeps-its-alignment.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `static-local-at-function-scope-blocks-speculation.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `static-new-body-init.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `static-order-shows-a-folded-table-test.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `static-table-promoted-until-its-second-user-exists.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `statics-read-into-locals-first-orders-gvn-reloads.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `store-after-the-if-swaps-this-and-arg-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `store-on-a-later-line-than-its-load-a-repeated-assignment.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `store-order-from-unchained-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `store-overwritten-in-the-join-is-a-missing-else.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `store-with-a-line-0-row-merged-from-an-if-and-its-fix-up.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `stored-argument-without-a-load.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `stored-true-and-returned-true-share-one-mov.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `stores-on-the-call-line-mean-temporaries.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `strcmp-argument-order-from-the-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `string-literal-in-the-constant-island-needs-a-second-user.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `string-literals-follow-definition-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `string-order-follows-definition-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `string-promotion-needs-the-other-users.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `string-switch-jump-table-is-an-if-chain.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `struct-copy-after-the-arithmetic.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `struct-copy-written-as-memcpy.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `struct-padding-copied-into-an-array.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `stub-callee-drops-argument-setup.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `stub-callees-change-callers.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `subscript-index-emitted-before-base-blocks-hoist.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `subtract-zero-store-kept.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `successive-getter-tests-through-one-reused-local.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `sunk-arms-statement-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `sunk-call-sequence-order-from-inlined-call-lines.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `sunk-calls-not-inlined.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `sunk-common-tail-needs-function-scope-locals.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `sunk-switch-tail-needs-matching-case-ends.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `swap-macro-arguments-from-the-dwarf-registers.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `switch-break-to-a-final-return-true.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-and-branch-order-from-the-line-table.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-continue-skips-shared-tail.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-order-from-inlined-call-lines.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `switch-case-order-from-state-ifs.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-order-sets-literal-pool-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `switch-case-return-as-if.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-case-vertex-order-sets-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `switch-cases-each-copy-the-same-statements.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-cases-reload-through-macro.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-cases-sunk-into-address-lookup-table.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-condition-masked-when-status-phi-has-only-constants.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-default-edge-lets-jump-threading-copy-the-next-block.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-default-null-rotates-the-outer-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `switch-defaults-spilled-in-compare-blocks.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-first-case-block-is-tested-last.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-from-an-if-chain-lets-lvi-thread-a-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-lookup-table-stopped-by-default.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-of-constant-stores-becomes-linear-map.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-scope-locals-bypassed-by-a-later-label-keep-own-slots.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `switch-table-kept-in-rodata-by-an-inlined-copy.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `switch-with-three-destinations-lowered-to-bit-tests.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `sxth-on-an-unsigned-short-parameter.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `tail-merged-call-keeps-the-first-branchs-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `tail-merged-stores-source-order-from-inlined-lines.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `tail-recursion-loop-shows-which-arguments-the-calls-pass.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `temporary-in-branch-swaps-later-loop-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `temporary-vectors-folded-into-each-result-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `term-written-first-is-reused-by-a-later-else-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `ternary-argument-vs-duplicated-call.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `ternary-between-member-loads-selects-an-address.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `ternary-classification-keeps-the-return-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `ternary-store-blocks-sinking.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `test-after-a-loop-kept-by-an-and-with-a-repeated-guard.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `test-after-an-if-else-threaded-past-by-its-stores.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `test-after-the-join-shares-the-arms-indentation.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `test-skipped-on-one-path-is-inside-the-other-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `test-with-two-alloca-loads-merged-last.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `this-forwarded-to-a-member-call-stays-live.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `this-passed-only-if-callee-used-it.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `threaded-retest-splits-a-shared-conversion.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `two-assignments-per-line-from-columns.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `two-bit-time-test-folds-to-and-compare.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `two-byte-value-masked-per-byte.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `two-calls-sunk-into-one-give-a-two-armed-ite.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `two-calls-sunk-into-one-with-a-phi-argument.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `two-case-switch-compares-by-value.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `two-constant-returns-merged-into-an-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `two-constant-test-returned-as-a-bool.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `two-flags-declaration-order-swaps-bodies.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `two-loads-of-one-field-mean-different-access-paths.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `two-locals-on-one-line-stack-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `two-switch-cases-sharing-code-through-a-variable-set-in-if-else.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `two-value-bitfield-test-as-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `unary-minus-first-term-swaps-the-vsub.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `uninitialised-switch-result-case-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `uninitialised-vector-shares-one-zero-register.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `unrolled-levels-of-a-tail-recursive-helper.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `unrolled-loop-guard-instead-of-loop-condition.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `unrolled-loop-last-iteration-merged-subtraction.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `unrolled-search-null-test-kept-per-iteration.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `unused-accumulator-shown-by-call-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `unused-const-global-dropped-shifts-every-section.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `unused-dwarf-local-changes-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `unused-dwarf-local-reorders-loop-constants.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `unused-function-scope-local-is-an-empty-loop.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `unused-local-initialiser-pins-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `unused-scanned-value-means-a-swapped-argument.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `value-kept-across-a-call-is-a-local-copy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `value-on-its-declaration-line-sunk-into-one-arm.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `value-reassigned-before-a-second-loop-shortens-a-live-range.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `value-reloaded-from-an-escaped-struct-after-a-call.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `value-retested-after-constructor-call.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `value-tests-folded-into-one-switch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `vector-components-in-core-registers-from-a-reuse-as-a-force.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-copied-field-by-field-in-a-macro.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-difference-without-an-inlined-operator.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `vector-divided-as-its-own-statement.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `vector-in-memory-because-a-later-call-takes-its-address.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-local-without-location-has-its-own-stack-slot.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vector-reference-filled-from-a-temporary.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `vector-scale-select-from-an-if-else.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `vector-stored-before-a-scaling.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `vector2d-from-vector-assignment-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `while-loop-continue-keeps-tests-apart.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `while-loop-counter-declared-above-reloads-in-the-preheader.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `while-over-a-const-table-looks-like-do-while.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `wide-flag-load-in-an-or-chain-means-flag-first.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `wrapped-index-compare-without-a-line.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `wrapper-laid-out-late-caller-calls-the-target.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `wrong-condition-costs-this-its-register.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `zero-field-out-of-struct-order-splits-the-memset.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `zero-materialised-after-a-call-is-a-null-initialised-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `zero-stores-from-a-value-initialised-member.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `zero-test-before-recipsqrt-is-the-sources.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `zero-test-with-the-loop-in-the-else-arm.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `zeroed-component-and-zero-factor.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `zeroed-member-added-into-keeps-zero-add.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `zeroed-pointer-register-in-an-error-path.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `zeroing-store-order-decides-early-store-forwarding.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `coerce-temporary-phis-follow-the-quick-path-count.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `add-row-on-the-line-before-is-a-cse-copy.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `address-taken-locals-scope-moves-a-reload.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `aggregate-initialised-array-gets-an-8-aligned-slot.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `and-formed-after-reassociate-keeps-the-source-order.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `and-operand-order-keeps-an-address-in-a-low-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `and-order-set-by-when-the-tests-merge.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-range-test-speculated-into-a-select.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `and-term-order-sets-literal-pool-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `and-term-order-sets-spill-slot-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `and-tree-order-from-fold-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `block-ending-before-the-final-return.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `bool-call-cmp1-from-the-loop-backedge-block-placement.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool-false-then-true-gives-const-value-one.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `bool-flag-set-beside-a-choice-threads-a-case-on-its-own-bit-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `bool-promoted-after-the-first-instcombine-keeps-i8-phis.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `boolean-phi-inversion-after-reassociate.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `byte-copy-columns-show-the-pointer-form.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `call-line-and-test-line-apart-is-two-statements.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `callee-order-shows-the-if-else-arm-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `case-block-jumps-into-another-cases-phi-block.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-flag-location-lists-pin-the-case-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-list-from-a-case-emptied-after-sroa.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `case-returning-the-default-value-works-as-an-empty-label.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `chained-assignment-from-two-operator-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `char-cast-narrows-byte-arithmetic-to-i8.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `columns-show-swapped-variable-names.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `compound-assignment-operand-is-a-named-copy.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `consecutive-phi-locals-keep-mem2reg-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `const-flag-in-the-dwarf-with-a-skipped-block.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `const-local-in-the-dwarf-is-not-the-switch-result.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-range-starting-at-the-test-is-a-speculated-assignment.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `copy-loop-vectorized-not-a-memcpy.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `counter-location-list-shows-a-down-counting-loop.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `counter-missing-from-some-loops-location-list.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `cu-type-lists.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `dbg-value-at-block-head-keeps-an-if-a-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `dead-copy-keeps-a-join-block-for-sunk-stores.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `dead-store-keeps-loads-for-reassociate-rank.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `default-argument-shortens-the-columns.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `default-before-the-chain-shares-the-failing-edges.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `double-compare-becomes-64-bit-integer-compare.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `each-branch-returns-on-its-own-for-the-tail-merged-call.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `early-continue-shows-as-shallower-blocks.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `else-decrement-after-unconditional-increment.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `escaped-temporary-reorders-second-sroa-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `flag-load-before-pointer-test-folds-the-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-location-list-from-a-blocks-first-instruction.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `flag-set-from-a-compare-tested-by-a-separate-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `flag-test-first-keeps-a-word-load-and-ands.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `flag-tested-with-equals-true-keeps-its-select-hoisted.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `for-or-while-sets-which-return-zero-is-tail-merged.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `getter-on-a-parameter-dangles-into-a-later-null-test.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `global-first-in-bss-from-a-removed-reference.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `global-read-early-sinks-above-a-call.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `group-last-branch-at-the-enclosing-and-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `if-chain-on-one-variable-becomes-the-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `if-converted-triangle-branches-to-the-early-exit.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `indexed-byte-stores-not-merged-from-an-unreassociated-address.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `init-loop-the-compiler-made-a-memset.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `initializer-stores-cross-the-prera-rescheduling-window.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inline-call-stops-store-forwarding-icmp-narrowed.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `inline-helper-local-type-picks-the-phi-copy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `inlined-away-calls-still-set-function-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `inlined-loop-start-moves-post-ra-scheduling.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-operator-arguments-without-locations-from-sunk-branches.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `inlined-parameter-constant-shows-a-literals-sign.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `inlined-reference-parameter-without-a-location-is-a-temporary.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `int-test-written-on-the-converted-float.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `integer-member-compared-with-a-float-constant.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `ite-with-both-constants-is-a-diamond-not-a-select.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `lexical-block-depth-shows-a-misplaced-scope.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `line-zero-rows-keep-the-previous-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `literal-pool-order-counts-the-empty-labels.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `load-test-first-lets-gvn-pre-the-reload.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `local-copied-from-an-earlier-value-instead-of-recomputed.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `local-copy-passed-after-a-member-store.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `local-scope-orders-the-cleanup-blocks.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `location-list-names-a-copy-of-a-local.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `location-list-order-places-a-codeless-statement.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `locationless-global-store-reorders-a-constructors-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `loop-base-carried-as-one-sum.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-bound-offset-belongs-in-the-initializer.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `loop-condition-shared-with-a-body-test.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-counter-type-from-an-inlined-copys-location-list.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `loop-exit-test-column-at-the-while-keyword.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-guard-at-the-enclosing-ifs-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `loop-invariant-assignment-with-no-line-row.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-latch-after-the-first-test-from-an-else-continue.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `loop-local-declared-in-the-if-speculates-the-add.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `machinecse-shares-a-zero-across-blocks.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `macro-body-of-a-braceless-if.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `member-wise-vector-fixes-neighbour-store-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-and-tests-take-the-and-column.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `merged-byte-stores-fill-line-gaps.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-store-hides-the-other-stores-lines.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-store-join-placed-by-the-return.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `min-max-arms-with-a-return-each.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `negated-range-test-sets-loop-invariant-registers.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `no-location-local-shares-another-locals-slot.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `not-flag-second-sets-the-arms-pool-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `not-pointer-swaps-the-branch-successors.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `not-pointer-test-swaps-the-failure-blocks-pool-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `not-vs-eq-false-decides-bool-phi-slicing.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `null-paths-into-a-switch-block-stop-load-pre.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `null-test-hoisted-early-keeps-ne-and-flips-spill-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `one-assignment-per-break-keeps-a-call-branched.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `one-inlined-pop-for-the-pre-loop-and-latch-pops.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `one-temp-default-orders-merge-phis.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `or-arm-split-keeps-predecessor-fmuls-apart.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-chain-tie-broken-by-merge-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-with-swapped-arms-rescales-a-placement-tie.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `pointer-increments-give-indexed-addressing.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-offset-expression-orders-loop-setup.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `pointer-reload-after-store-is-sunk-allocations.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `pointer-typed-local-has-no-const-location.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `positive-version-arm-fixes-inlined-reader-registers.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `register-test-on-a-load-tests-column.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `reload-row-on-the-decrement-line-splits-an-if.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `repeated-tail-test-keeps-a-zext-for-a-late-merge.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `reread-getter-before-a-loop-places-the-split-outer-header.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `retested-condition-duplicates-the-code-between.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `same-pointer-passed-as-parameter-or-typed-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `separate-flag-assignment-stops-jumpthreading-load-pre.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `separate-if-instead-of-else-blocks-the-hoist.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `signed-constant-location-shows-int-not-typedef.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `slp-store-chains-split-by-type.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `slp-vectorised-phis-from-mem2reg-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `stacked-case-labels-reround-case-block-frequencies.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `stacked-empty-labels-dropped-after-lone-ones.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `static-const-locals-have-no-location.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `static-local-at-function-scope-shifts-mem2reg-order.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `stop-flag-loop-retested-only-after-calls.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `stop-test-after-the-arms-keeps-unrolled-subtractions-apart.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `storing-default-constructor-with-a-bss-global.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `sunk-call-line-names-the-first-written-copy.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `swapped-local-names-make-the-dwarf-order-look-wrong.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `swapped-local-roles-look-like-swapped-slots.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `switch-chain-order-from-the-block-after-the-compare.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-successor-count-rescales-a-placement-tie.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `tail-merged-case-call-sets-function-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `ternary-initialiser-narrows-the-load.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `test-after-a-block-copied-into-one-branch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `test-of-a-clamped-value-folded-through-the-select.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `translate-member-stores-vs-vector-copy.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `two-load-or-term-merges-late.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `two-returns-in-a-locals-scope-sink-into-one-call.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `unary-minus-in-the-columns-sets-reassociate-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `unnamed-stack-object-is-a-by-value-temporary.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `unused-block-locals-at-function-scope-are-statics.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `unused-dwarf-local-copy-reorders-loads-for-rank.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `unused-looking-flag-skips-a-later-retest.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `vector-xy-as-integers-from-a-componentwise-copy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `zero-initialiser-off-quick-path-leaves-a-location.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `zeroing-row-at-statement-start-is-a-call.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `a-loop-with-argument-columns-was-tail-recursion.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `abs-macro-compare-seeds-the-slp-vectoriser.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `accessor-member-store-reorders-later-loads.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `and-condition-order-from-a-kept-sign-extension.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm-assigns-then-compound-gives-a-phi-with-no-local.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-32-bit-loop-compare-shows-a-pointer-walk.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-32-bit-size-terms-under-a-64-bit-sum.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-64bit-or-shows-operands-widened-first.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-add-order-shows-a-narrowing-cast.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-bit-tests-where-the-original-has-a-jump-table.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-bitfield-merge-lands-on-the-later-statement.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `arm64-bool-select-kept-means-if-else.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `arm64-branch-arithmetic-without-line-rows-is-written-out.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-call-after-the-address-is-a-store-merged-into-a-memset.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-call-before-the-if-on-the-then-line-was-in-both-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-case-order-splits-a-tail-merged-group.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-chained-assignment-from-equal-columns.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-chained-assignment-store-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-cheap-second-test-keeps-two-address-computations.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-clamp-in-one-statement-from-inlined-call-lines.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-cmp-above-csel-operands-is-a-later-conversion.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-cmp-zero-le-means-a-block-between.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-common-load-in-both-arms-shows-a-test-before-it.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-compare-before-a-readnone-call-is-an-if-else-sunk-into-the-join.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-compare-before-call-select-after-means-if-else-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-compare-operand-order-from-a-pointer-cast.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-compare-operands-swapped-by-a-trunc-in-the-loop-test.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-compound-assignment-loads-rhs-first.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-confirms-natural-store-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-constant-column-shows-a-test-that-was-sunk.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-covered-bitfield-switch-bitmap.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-csel-condition-shows-ternary-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-cset-and-tbz-shows-the-false-arm-first-in-the-ir.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-cset-order-shows-statement-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-dead-member-address-from-a-call-keeps-a-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-direct-pnodes-index-when-no-inlined-call.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-else-return-gives-an-edge-its-own-return-block.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-entry-block-constant-shows-a-non-short-circuit-or.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-equal-index-from-the-guard-orders-licm-hoists.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-fcvtzs-shows-a-16-bit-cast.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-first-referencing-definition-sets-comdat-fde-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-float-conversion-sign-shows-the-cast-width.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-float-member-stops-a-loop-interleaving.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-fmin-is-a-compare-without-nnan.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-getters-after-an-or-keep-two-bit-tests-apart.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `arm64-hoist-needs-both-arms-to-start-alike.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-hoisted-timer-load-shows-operand-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-hoisted-zext-shows-a-pointer-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-if-else-store-merges-with-the-then-store.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-increment-on-its-own-line-changes-the-return-register.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-increment-order-picks-the-lsr-form.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-index-arithmetic-shows-int-index.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-inline-at-the-declaration-line.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-inline-key-function.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-inlined-call-ranges-tell-swapped-locals.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-inlined-callee-order-from-its-out-of-line-line-table.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-inlined-parameter-on-a-mask-means-a-statement.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-integer-store-left-out-of-a-float-store-merge.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-inverted-test-orders-a-constant-before-a-phi-copy.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-jump-table-shows-a-second-case-group.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-keeps-an-index-round-trip-test.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-lexical-block-and-zero-initialiser-set-the-phi-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-loaded-order-against-mul-order-is-a-sign-extended-operand.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-lone-component-load-is-a-dead-copy-into-an-unused-local.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-long-mask-keeps-an-index-64-bit.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-loop-and-exit-share-a-hoisted-first-load.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-loop-bound-from-the-size-before-its-last-increment.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-lsr-merges-a-pointer-and-a-counter.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-mapping-symbol-marks-a-merged-entry.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-mem-initializers-change-inlined-store-merging.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-member-updates-on-one-row-are-a-constructor-assignment.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-memcpy-computes-the-destination-first.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-memmove-from-a-copied-temporary.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-memset-without-tail-call-is-a-counter-loop.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-merged-case-stores-show-which-case-is-last.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-merged-line-0-tail-then-a-real-line-is-after-the-join.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-merged-min-max-is-a-macro-on-one-line.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-merged-pointer-stores-show-statement-order.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-merged-tail-call-counts-in-the-scheduler.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-mvn-index-is-pointer-minus-count.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-narrow-loop-compare-shows-a-zero-extended-counter.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-negated-compare-keeps-its-constant.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-negated-or-tests-share-one-return.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-no-row-on-the-last-return-means-a-return-per-arm.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-not-on-a-short-keeps-it-narrow.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-null-mem-initializer-keeps-the-store-early.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-one-case-group-per-body.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-one-i64-copy-is-a-memcpy-sroa-could-not-see.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-one-line-columns-spell-a-hoisted-local.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-only-compare-is-a-64-bit-constant.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-only-quick-path-allocas-flip-a-join-phi-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-operand-computed-after-a-call-comes-later.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-operand-order-from-the-columns.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-per-arch-lines-in-the-line-table.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-phi-order-from-an-inlined-constant-getter.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-pointer-plus-one-is-not-index-plus-one.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-pointer-stepped-in-for-keeps-a-32-bit-counter.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-pre-placed-address-shows-an-inlined-getter-that-left-no-code.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-products-without-rows-were-sunk-from-two-arms.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-redundant-loop-guard-moves-a-flag.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-reference-getter-merges-return-arms.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-register-returned-temporary-changes-phi-order.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-script-params-shapes.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-second-sxtw-is-a-flag-still-true-on-the-skipped-path.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-separate-terms-share-a-multiply.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-sext-of-a-truncated-iv-is-a-running-counter.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-shared-fneg-stays-a-separate-fneg.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-shared-multiply-operand-order-stops-hoisting.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `arm64-shared-null-return-keeps-a-zeroing-move.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-shared-tail-shows-loop-exit-through-null.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-size-t-arithmetic-shows-sizeof.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-spill-slot-order-shows-a-two-value-switch.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-start-unknown-to-indvars-widens-the-counter-fully.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-statement-repeated-in-both-branches.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-statement-without-rows-placed-by-its-inlined-call-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-store-column-at-an-inner-brace-is-an-initialiser.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-store-in-an-else-block-makes-the-next-if-sink-its-arms.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-store-merge-follows-dag-chain-groups.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-store-order-puts-an-if-else-pair-first.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-store-sinking-shows-early-return-or-nesting.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-store-sunk-from-both-arms-has-no-row.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `arm64-stores-on-the-if-line-were-in-both-arms.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-string-pool-order-follows-global-definitions.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-string-pool-order-shows-the-arms-source-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-string-with-an-embedded-nul-is-in-plain-rodata.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-struct-copy-skips-tail-padding.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `arm64-struct-packed-to-4.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `arm64-sub-then-sxtw-shows-unsigned-arithmetic.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-switch-cases-that-return-keep-their-stores.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-switch-first-case-zero-extended.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-switch-on-the-bitfield-keeps-the-raw-byte.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `arm64-tail-merge-follows-the-block-before-the-join.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `arm64-tbnz-on-a-bool8-means-one-shared-test.md` | [4.8 Bools, flags and bitfields](../decompiling.md#48-bools-flags-and-bitfields) |
| `arm64-ternary-argument-vs-if-else-calls.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-three-line-chained-assignment-merges-the-inner-stores.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-two-instruction-return-blocks-show-separate-case-returns.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `arm64-two-store-loop.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `arm64-unlined-fadd-after-the-loop-phis.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-unrolled-loop-repeats-the-same-columns.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-vectorised-loop-means-a-minus-one-bound.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-weak-vtable-order-follows-header-order.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `arm64-widened-counter-shows-a-dead-body-indexed.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-word-size-constant-shows-sizeof.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `arm64-wraparound-index-is-a-modulo.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `arm64-zero-extended-pointer-id.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `armv7-hoists-away-a-size-test-arm64-keeps.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `assignment-from-a-temporary-merges-copied-floats.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `bitwise-and-test-is-one-line-table-row.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `bool-call-test-cmp-1-means-fail-block-first.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `bool16-getter-shifted-leaves-a-16-bit-mask.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `break-through-local-scope-shares-cleanup-block.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `byte-range-test-uxtb-from-early-narrowing.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `case-value-assigned-is-separate-constant-cases.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `cast-types-in-the-dwarf-show-plugin-accessors.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `chained-assignment-shows-as-three-columns.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `clamp-macro-on-expression-gives-bool-and-or.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `coalescer-block-priority-leaves-copy-in-single-pred-block.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `columns-name-a-reused-local.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `columns-spell-the-statement.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `compare-on-the-wrong-member-shortens-a-live-range.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `compare-with-no-line-row-shows-a-test-that-folded.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-location-from-an-unrelated-branch-to-the-end.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `constant-location-list-shows-a-default-at-the-declaration.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `copy-through-cvector-cast-schedules-differently-on-arm64.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `dead-read-before-a-call-orders-its-argument-loads.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `dead-stores-keep-index-arithmetic.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `duplicated-case-body-redoes-block-placement.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `empty-if-keeps-a-sum-on-its-own-line.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `fcmp-oge-branch-canonicalised-swaps-successors.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `filtered-gang-loop-fixes-register-allocation.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `flag-switch-threaded-first-reuses-a-load.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `float-literal-keeps-a-then-block-from-speculation.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `folded-block-shows-as-one-more-tab.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `for-inc-reattaches-backedges-late.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `if-and-operands-swapped-set-loop-allocation.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `if-line-on-an-arithmetic-shows-hoisted-arms.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `indexing-a-pointer-local-sets-the-iv-phi-order.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `inlined-callee-local-declared-late-sets-caller-allocation.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `inverted-if-decides-a-block-frequency-tie.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `jump-table-entry-changes-spill-placement.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `jump-threading-cost-at-threshold-duplicates-a-call.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `jump-threading-cost-from-a-size-spelling.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `line-0-arithmetic-after-a-join-was-sunk-from-both-arms.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `line-0-store-before-a-join-is-a-merged-store.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `links-alone-differs-all-functions-match.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `load-before-a-libm-call-is-a-discarded-inline.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `locals-named-the-other-way-round.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `location-lists-show-jumpthreading-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `loop-store-order-decides-tail-sinking.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `memcpyopt-run-split-by-a-dead-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `memset-goes-before-the-first-unmergeable-store.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `merged-and-branch-hides-a-null-test-from-jump-threading.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `merged-case-calls-leave-a-line-0-call.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `merged-range-check-hides-a-third-operand.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `multiply-after-a-call-from-reassociate.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `ne-chains-in-one-if-look-like-switches.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `not-equal-tests-keep-a-block-for-the-phi-constants.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-chain-tie-reassociate-leaf-order.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-in-a-threaded-test-reverses-the-join-phis.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `or-operand-order-moves-blocks-only.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `or-order-in-inlined-callee-sets-caller-allocation.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `parameter-cleared-in-one-arm-threads-a-later-test.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `phi-of-a-zero-extended-argument-shows-sunk-returns.md` | [4.4 Calls, inlining and what's inline in headers](../decompiling.md#44-calls-inlining-and-whats-inline-in-headers) |
| `phi-order-keeps-a-zero-from-being-hoisted-over-a-guard.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `pool-entries-of-one-symbol-hide-from-reloc-order.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `promoted-byte-keeps-a-zext-user-for-instcombine.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `range-test-rows-tell-switch-from-or-chain.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `range-test-zext-placement-decides-speculation.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `reassociate-rank-follows-phi-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `reassociate-sorts-the-factors-of-one-multiply-by-block.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `recomputed-plane-distance-sets-vector-add-order.md` | [4.6 Floats: operand order, constants, conversions, clamps](../decompiling.md#46-floats-operand-order-constants-conversions-clamps) |
| `register-split-from-a-conversion-elsewhere.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `repeated-and-pairs-compare-chain-first-pair.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `return-inside-locals-scope-keeps-cleanup-block.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `second-compare-on-line-0-is-a-switch.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `shared-case-labels-double-a-blocks-frequency.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `shared-compare-keeps-an-else-if-out-of-a-switch.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `shared-ternary-block-keeps-ite-diamond.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `sizeof-arithmetic-swaps-an-arm64-add.md` | [4.7 Signedness, narrow loads and integer shapes](../decompiling.md#47-signedness-narrow-loads-and-integer-shapes) |
| `skipped-byte-accounting-changes-loop-layout.md` | [4.5 Loops](../decompiling.md#45-loops) |
| `speculated-select-into-the-return-block-gets-its-own-ret.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `stack-realigned-for-a-vectorised-copy.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `statement-after-if-else-duplicated-in-both-branches.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `static-definition-position-sets-comdat-fde-order.md` | [4.10 Data, sections, symbols and link order](../decompiling.md#410-data-sections-symbols-and-link-order) |
| `store-before-load-through-a-cse-d-address.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `store-split-across-lines-and-prera-strd-pairing.md` | [4.3 Statement and store order](../decompiling.md#43-statement-and-store-order) |
| `stores-with-no-line-before-a-branch-were-hoisted.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `struct-copied-across-loop-keeps-half-phi.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `sunk-and-term-operand-keeps-first-test-unmerged.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `swap-through-reference-inline-gives-integer-copies.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `switch-case-break-not-return-merges-the-final-store.md` | [4.2 Conditions, branch layout and early returns](../decompiling.md#42-conditions-branch-layout-and-early-returns) |
| `switch-case-order-sets-phi-copy-coalescing.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `switch-table-hole-value-shows-a-removed-first-case.md` | [4.1 Switches, case order and literal pools](../decompiling.md#41-switches-case-order-and-literal-pools) |
| `two-globals-swap-registers-on-interval-size.md` | [4.9 Registers, locals, stack slots and copies](../decompiling.md#49-registers-locals-stack-slots-and-copies) |
| `vectorised-copy-columns-name-the-first-scalar-copy.md` | [4.11 Reading the DWARF and the line table](../decompiling.md#411-reading-the-dwarf-and-the-line-table) |
| `while-and-operand-order-sets-loop-frequency.md` | [4.5 Loops](../decompiling.md#45-loops) |
