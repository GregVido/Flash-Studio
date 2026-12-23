# AVM2 instruction checks

Flash Player 32 SDK · 2026-12-22 · [Machine-readable results](../avm2-snapshot.json)

[Class index](README.md#class-and-interface-index) · [P-code fixtures](../../benchmarks/avm2/Opcodes.pcode) · [Format tests](../../benchmarks/avm2/opcode_checks.py)

**165 of 165 emitted instructions** have passing behavioral scenarios. The occurrence count is static. A scenario checks the outcome of a method containing that opcode. Debug markers are checked for preservation of execution state.

**192 format checks** include 15 expected rejections. Round trip means an independent fixture reassembles byte for byte. A blank scenario column means the Lab has no execution evidence for that opcode.

In a separate Flash Player 32 check, a method containing `deletepropertylate` was rejected with error 1011. The format test can still round-trip its encoding. The benchmark uses `deleteproperty` for executable deletion tests.

| Instruction | Format test | Occurrences | Lab scenarios |
| --- | --- | ---: | --- |
| `bkpt` | Round trip | 1 | `opcode-literals` |
| `nop` | Round trip | 1 | `opcode-literals` |
| `throw` | Round trip | 57 | `opcode-throw` |
| `getsuper` | Round trip | 1 | `opcode-dispatch-base` |
| `setsuper` | Round trip | 1 | `opcode-dispatch-base` |
| `dxns` | Round trip | 1 | `opcode-xml` |
| `dxnslate` | Round trip | 1 | `opcode-xml` |
| `kill` | Round trip | 288 | `opcode-iteration`, `opcode-registers`, `opcode-throw` |
| `label` | Round trip | 135 | `opcode-iteration`, `opcode-literals` |
| `lf32x4` | Round trip | 0 |  |
| `sf32x4` | Round trip | 0 |  |
| `ifnlt` | Round trip | 6 | `opcode-branches` |
| `ifnle` | Round trip | 2 | `opcode-branches` |
| `ifngt` | Round trip | 9 | `opcode-branches` |
| `ifnge` | Round trip | 4 | `opcode-branches` |
| `jump` | Round trip | 366 | `opcode-branches`, `opcode-iteration`, `opcode-throw` |
| `iftrue` | Round trip | 90 | `opcode-dispatch`, `opcode-iteration` |
| `iffalse` | Round trip | 1479 | `opcode-dispatch`, `opcode-dispatch-base`, `opcode-stack-evaluation`, `opcode-stack-merge` |
| `ifeq` | Round trip | 11 | `opcode-branches` |
| `ifne` | Round trip | 49 | `opcode-branches` |
| `iflt` | Round trip | 31 | `opcode-branches` |
| `ifle` | Round trip | 1 | `opcode-branches` |
| `ifgt` | Round trip | 1 | `opcode-branches` |
| `ifge` | Round trip | 1 | `opcode-branches` |
| `ifstricteq` | Round trip | 27 | `opcode-branches` |
| `ifstrictne` | Round trip | 35 | `opcode-branches` |
| `lookupswitch` | Round trip | 29 | `opcode-dispatch` |
| `pushwith` | Round trip | 1 | `opcode-literals` |
| `popscope` | Round trip | 156 | `opcode-dispatch-base`, `opcode-literals`, `opcode-throw` |
| `nextname` | Round trip | 1 | `opcode-iteration` |
| `hasnext` | Round trip | 1 | `opcode-iteration` |
| `pushnull` | Round trip | 975 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-object`, `opcode-pool`, `opcode-stack-evaluation`, `opcode-throw` |
| `pushundefined` | Round trip | 3 | `opcode-literals`, `opcode-object`, `opcode-throw` |
| `pushfloat` | Round trip | 0 |  |
| `nextvalue` | Round trip | 37 | `opcode-iteration` |
| `pushbyte` | Round trip | 4483 | `opcode-branches`, `opcode-dispatch`, `opcode-dispatch-base`, `opcode-iteration`, `opcode-memory-float`, `opcode-memory-int`, `opcode-object`, `opcode-pool`, `opcode-stack-evaluation`, `opcode-throw` |
| `pushshort` | Round trip | 525 | `opcode-branches`, `opcode-memory-int` |
| `pushtrue` | Round trip | 331 | `opcode-literals` |
| `pushfalse` | Round trip | 231 | `opcode-literals`, `opcode-object` |
| `pushnan` | Round trip | 26 | `opcode-literals` |
| `pop` | Round trip | 3628 | `opcode-dispatch-base`, `opcode-throw` |
| `dup` | Round trip | 1649 | `opcode-arithmetic`, `opcode-dispatch-base`, `opcode-iteration`, `opcode-throw` |
| `swap` | Round trip | 72 | `opcode-arithmetic`, `opcode-stack-merge`, `opcode-throw` |
| `pushstring` | Round trip | 3221 | `opcode-dispatch-base`, `opcode-object`, `opcode-pool`, `opcode-throw` |
| `pushint` | Round trip | 200 | `opcode-pool` |
| `pushuint` | Round trip | 1 | `opcode-pool` |
| `pushdouble` | Round trip | 360 | `opcode-pool` |
| `pushscope` | Round trip | 944 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-object`, `opcode-pool`, `opcode-throw`, `opcode-types` |
| `pushnamespace` | Round trip | 1 | `opcode-pool` |
| `hasnext2` | Round trip | 38 | `opcode-iteration` |
| `li8` | Round trip | 1 | `opcode-memory-int` |
| `li16` | Round trip | 1 | `opcode-memory-int` |
| `li32` | Round trip | 2 | `opcode-memory-int`, `opcode-memory-range` |
| `lf32` | Round trip | 1 | `opcode-memory-float` |
| `lf64` | Round trip | 1 | `opcode-memory-float` |
| `si8` | Round trip | 1 | `opcode-memory-int` |
| `si16` | Round trip | 1 | `opcode-memory-int` |
| `si32` | Round trip | 1 | `opcode-memory-int` |
| `sf32` | Round trip | 1 | `opcode-memory-float` |
| `sf64` | Round trip | 1 | `opcode-memory-float` |
| `newfunction` | Round trip | 129 | `opcode-dispatch-base`, `opcode-iteration` |
| `call` | Round trip | 23 | `opcode-stack-evaluation` |
| `construct` | Round trip | 47 | `opcode-pool` |
| `callmethod` | Round trip | 0 |  |
| `callstatic` | Round trip | 1 | `opcode-pool` |
| `callsuper` | Round trip | 1 | `opcode-dispatch-base` |
| `callproperty` | Round trip | 3756 | `opcode-dispatch-base`, `opcode-throw` |
| `returnvoid` | Round trip | 366 | `opcode-dispatch-base`, `opcode-object` |
| `returnvalue` | Round trip | 359 | `opcode-arithmetic`, `opcode-bits`, `opcode-branches`, `opcode-coercion`, `opcode-dispatch`, `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-memory-float`, `opcode-memory-int`, `opcode-memory-range`, `opcode-number`, `opcode-object`, `opcode-order`, `opcode-pool`, `opcode-registers`, `opcode-scalar`, `opcode-sign`, `opcode-stack-evaluation`, `opcode-stack-merge`, `opcode-throw`, `opcode-types`, `opcode-unary`, `opcode-xml` |
| `constructsuper` | Round trip | 10 | `opcode-dispatch-base` |
| `constructprop` | Round trip | 706 | `opcode-dispatch-base` |
| `callsuperid` | Expected rejection | 0 |  |
| `callproplex` | Round trip | 5 | `opcode-dispatch-base` |
| `callinterface` | Round trip | 0 |  |
| `callsupervoid` | Round trip | 1 | `opcode-dispatch-base` |
| `callpropvoid` | Round trip | 1 | `opcode-object` |
| `sxi1` | Round trip | 1 | `opcode-sign` |
| `sxi8` | Round trip | 1 | `opcode-sign` |
| `sxi16` | Round trip | 1 | `opcode-sign` |
| `applytype` | Round trip | 38 | `opcode-pool` |
| `pushfloat4` | Round trip | 0 |  |
| `newobject` | Round trip | 63 | `opcode-dispatch-base`, `opcode-object`, `opcode-throw` |
| `newarray` | Round trip | 192 | `opcode-bits`, `opcode-literals`, `opcode-number`, `opcode-object`, `opcode-order`, `opcode-pool`, `opcode-registers`, `opcode-scalar`, `opcode-stack-merge`, `opcode-types`, `opcode-unary`, `opcode-xml` |
| `newactivation` | Round trip | 126 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-throw` |
| `newclass` | Round trip | 11 | `opcode-dispatch-base` |
| `getdescendants` | Round trip | 2 | `opcode-xml` |
| `newcatch` | Round trip | 107 | `opcode-throw` |
| `deldescendants` | Round trip | 0 |  |
| `findpropstrict` | Round trip | 2411 | `opcode-dispatch-base`, `opcode-pool` |
| `findproperty` | Round trip | 31 | `opcode-dispatch-base` |
| `finddef` | Round trip | 1 | `opcode-pool` |
| `getlex` | Round trip | 5 | `opcode-literals`, `opcode-pool`, `opcode-types` |
| `setproperty` | Round trip | 587 | `opcode-object` |
| `getlocal` | Round trip | 1409 | `opcode-iteration`, `opcode-object`, `opcode-registers` |
| `setlocal` | Round trip | 841 | `opcode-iteration`, `opcode-object` |
| `getglobalscope` | Round trip | 36 | `opcode-dispatch-base` |
| `getscopeobject` | Round trip | 2815 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-throw` |
| `getproperty` | Round trip | 4646 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-object`, `opcode-pool`, `opcode-xml` |
| `getouterscope` | Round trip | 1 | `opcode-pool` |
| `initproperty` | Round trip | 139 | `opcode-dispatch-base` |
| `setpropertylate` | Expected rejection | 0 |  |
| `deleteproperty` | Round trip | 6 | `opcode-object` |
| `deletepropertylate` | Round trip | 0 |  |
| `getslot` | Round trip | 1873 | `opcode-dispatch-base`, `opcode-pool`, `opcode-throw` |
| `setslot` | Round trip | 1003 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-throw` |
| `getglobalslot` | Round trip | 1 | `opcode-pool` |
| `setglobalslot` | Round trip | 0 |  |
| `convert_s` | Round trip | 1 | `opcode-coercion` |
| `esc_xelem` | Round trip | 1 | `opcode-xml` |
| `esc_xattr` | Round trip | 1 | `opcode-xml` |
| `convert_i` | Round trip | 206 | `opcode-iteration`, `opcode-scalar` |
| `convert_u` | Round trip | 176 | `opcode-scalar` |
| `convert_d` | Round trip | 59 | `opcode-scalar` |
| `convert_b` | Round trip | 3204 | `opcode-dispatch-base`, `opcode-object`, `opcode-scalar` |
| `convert_o` | Round trip | 1 | `opcode-coercion` |
| `checkfilter` | Round trip | 1 | `opcode-xml` |
| `convert_f` | Round trip | 0 |  |
| `unplus` | Round trip | 0 |  |
| `convert_f4` | Round trip | 0 |  |
| `coerce` | Round trip | 1709 | `opcode-dispatch-base`, `opcode-object`, `opcode-pool`, `opcode-throw` |
| `coerce_b` | Round trip | 1 | `opcode-scalar` |
| `coerce_a` | Round trip | 138 | `opcode-iteration`, `opcode-object`, `opcode-throw` |
| `coerce_i` | Round trip | 1 | `opcode-scalar` |
| `coerce_d` | Round trip | 1 | `opcode-scalar` |
| `coerce_s` | Round trip | 274 | `opcode-coercion`, `opcode-iteration` |
| `astype` | Round trip | 1 | `opcode-types` |
| `astypelate` | Round trip | 86 | `opcode-types` |
| `coerce_u` | Round trip | 1 | `opcode-scalar` |
| `coerce_o` | Round trip | 1 | `opcode-coercion` |
| `negate` | Round trip | 5 | `opcode-unary` |
| `increment` | Round trip | 4 | `opcode-unary` |
| `inclocal` | Round trip | 1 | `opcode-registers` |
| `decrement` | Round trip | 1 | `opcode-unary` |
| `declocal` | Round trip | 1 | `opcode-registers` |
| `typeof` | Round trip | 1 | `opcode-unary` |
| `not` | Round trip | 218 | `opcode-unary` |
| `bitnot` | Round trip | 1 | `opcode-bits` |
| `add` | Round trip | 582 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-memory-float`, `opcode-stack-evaluation` |
| `subtract` | Round trip | 87 | `opcode-number` |
| `multiply` | Round trip | 72 | `opcode-number` |
| `divide` | Round trip | 25 | `opcode-number` |
| `modulo` | Round trip | 13 | `opcode-number` |
| `lshift` | Round trip | 4 | `opcode-bits` |
| `rshift` | Round trip | 1 | `opcode-bits` |
| `urshift` | Round trip | 19 | `opcode-bits` |
| `bitand` | Round trip | 19 | `opcode-bits` |
| `bitor` | Round trip | 20 | `opcode-bits`, `opcode-branches` |
| `bitxor` | Round trip | 2 | `opcode-bits` |
| `equals` | Round trip | 1224 | `opcode-dispatch-base`, `opcode-order` |
| `strictequals` | Round trip | 240 | `opcode-dispatch-base`, `opcode-order`, `opcode-throw` |
| `lessthan` | Round trip | 62 | `opcode-order` |
| `lessequals` | Round trip | 12 | `opcode-order` |
| `greaterthan` | Round trip | 68 | `opcode-order` |
| `greaterequals` | Round trip | 27 | `opcode-order` |
| `instanceof` | Round trip | 1 | `opcode-types` |
| `istype` | Round trip | 1 | `opcode-types` |
| `istypelate` | Round trip | 53 | `opcode-dispatch-base`, `opcode-types` |
| `in` | Round trip | 7 | `opcode-object` |
| `increment_i` | Round trip | 61 | `opcode-unary` |
| `decrement_i` | Round trip | 1 | `opcode-unary` |
| `inclocal_i` | Round trip | 1 | `opcode-registers` |
| `declocal_i` | Round trip | 1 | `opcode-registers` |
| `negate_i` | Round trip | 1 | `opcode-arithmetic` |
| `add_i` | Round trip | 10 | `opcode-arithmetic`, `opcode-memory-float`, `opcode-memory-int` |
| `subtract_i` | Round trip | 2 | `opcode-arithmetic` |
| `multiply_i` | Round trip | 1 | `opcode-arithmetic` |
| `getlocal0` | Round trip | 2646 | `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-object`, `opcode-pool`, `opcode-throw`, `opcode-types` |
| `getlocal1` | Round trip | 1420 | `opcode-arithmetic`, `opcode-bits`, `opcode-branches`, `opcode-coercion`, `opcode-dispatch`, `opcode-dispatch-base`, `opcode-iteration`, `opcode-literals`, `opcode-memory-float`, `opcode-memory-int`, `opcode-memory-range`, `opcode-number`, `opcode-object`, `opcode-order`, `opcode-pool`, `opcode-registers`, `opcode-scalar`, `opcode-sign`, `opcode-stack-evaluation`, `opcode-stack-merge`, `opcode-throw`, `opcode-types`, `opcode-unary`, `opcode-xml` |
| `getlocal2` | Round trip | 911 | `opcode-arithmetic`, `opcode-bits`, `opcode-branches`, `opcode-dispatch`, `opcode-iteration`, `opcode-memory-float`, `opcode-memory-int`, `opcode-number`, `opcode-object`, `opcode-order`, `opcode-registers`, `opcode-stack-evaluation`, `opcode-stack-merge`, `opcode-xml` |
| `getlocal3` | Round trip | 643 | `opcode-iteration`, `opcode-memory-float`, `opcode-object`, `opcode-registers`, `opcode-stack-merge` |
| `setlocal0` | Round trip | 1 | `opcode-literals` |
| `setlocal1` | Round trip | 379 | `opcode-dispatch-base`, `opcode-pool`, `opcode-throw` |
| `setlocal2` | Round trip | 457 | `opcode-iteration`, `opcode-object`, `opcode-throw` |
| `setlocal3` | Round trip | 332 | `opcode-iteration`, `opcode-object` |
| `invalid` | Expected rejection | 0 |  |
| `abs_jump` | Expected rejection | 0 |  |
| `debug` | Round trip | 1 | `opcode-literals` |
| `debugline` | Round trip | 1 | `opcode-literals` |
| `debugfile` | Round trip | 1 | `opcode-literals` |
| `bkptline` | Round trip | 1 | `opcode-literals` |
| `timestamp` | Round trip | 1 | `opcode-literals` |
| `verifypass` | Expected rejection | 0 |  |
| `alloc` | Expected rejection | 0 |  |
| `mark` | Expected rejection | 0 |  |
| `wb` | Expected rejection | 0 |  |
| `prologue` | Expected rejection | 0 |  |
| `sendenter` | Expected rejection | 0 |  |
| `doubletoatom` | Expected rejection | 0 |  |
| `sweep` | Expected rejection | 0 |  |
| `codegenop` | Expected rejection | 0 |  |
| `verifyop` | Expected rejection | 0 |  |
| `decode` | Expected rejection | 0 |  |
