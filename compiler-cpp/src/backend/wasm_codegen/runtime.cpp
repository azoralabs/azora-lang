// The WebAssembly backend's linear-memory runtime, kept verbatim: each
// function group is included in a module only when the code uses it.
#include "backend/wasm_codegen.h"

#include "base/text.h"

namespace azora {

// The heap is a table of free-list heads followed by blocks. A block is an
// 8-byte header - its size class, then a live/free tag - and a payload of
// `1 << class` bytes, so every payload is 8-aligned. `__alloc` reuses a freed
// block of the same class (zeroing it, as fresh memory is) or takes new
// memory, growing it when needed. `__free` accepts null, and traps on a
// pointer whose block is not live: a double purge, an interior pointer or
// memory the allocator never handed out. Exhaustion traps like LLVM's abort.
const std::string& wasmAllocatorRuntime() {
    static const std::string text = std::string(R"WAT(
  (func $__heap_take (param $bytes i32) (result i32)
    (local $p i32) (local $end i64) (local $have i64)
    (local.set $p (global.get $__heap))
    (local.set $end (i64.add (i64.extend_i32_u (local.get $p)) (i64.extend_i32_u (local.get $bytes))))
    (if (i64.ge_u (local.get $end) (i64.const 4294967296)) (then unreachable))
    (local.set $have (i64.shl (i64.extend_i32_u (memory.size)) (i64.const 16)))
    (if (i64.gt_u (local.get $end) (local.get $have))
      (then
        (if (i32.eq
              (memory.grow (i32.wrap_i64 (i64.shr_u (i64.add (i64.sub (local.get $end) (local.get $have)) (i64.const 65535)) (i64.const 16))))
              (i32.const -1))
          (then unreachable))))
    (global.set $__heap (i32.wrap_i64 (local.get $end)))
    (local.get $p))
  (func $__alloc (param $size i32) (result i32)
    (local $class i32) (local $head i32) (local $block i32)
    (if (i32.gt_u (local.get $size) (i32.const )WAT") +
        str(WASM_MAX_ALLOC) +
        R"WAT()) (then unreachable))
    (local.set $class (i32.const )WAT" +
        str(WASM_MIN_CLASS) +
        R"WAT())
    (if (i32.gt_u (local.get $size) (i32.const )WAT" +
        str(1 << WASM_MIN_CLASS) +
        R"WAT())
      (then (local.set $class (i32.sub (i32.const 32) (i32.clz (i32.sub (local.get $size) (i32.const 1)))))))
    (local.set $head (i32.add (global.get $__free_lists) (i32.shl (local.get $class) (i32.const 2))))
    (local.set $block (i32.load (local.get $head)))
    (if (local.get $block)
      (then
        (i32.store (local.get $head) (i32.load offset=8 (local.get $block)))
        (memory.fill (i32.add (local.get $block) (i32.const 8)) (i32.const 0) (local.get $size)))
      (else
        (local.set $block (call $__heap_take (i32.add (i32.const 8) (i32.shl (i32.const 1) (local.get $class)))))))
    (i32.store (local.get $block) (local.get $class))
    (i32.store offset=4 (local.get $block) (i32.const )WAT" +
        str(WASM_BLOCK_LIVE) +
        R"WAT())
    (i32.add (local.get $block) (i32.const 8)))
  (func $__free (param $p i32)
    (local $block i32) (local $class i32) (local $head i32)
    (if (i32.eqz (local.get $p)) (then (return)))
    (if (i32.or
          (i32.or
            (i32.lt_u (local.get $p) (i32.add (global.get $__free_lists) (i32.const )WAT" +
        str(WASM_FREE_LIST_BYTES + 8) +
        R"WAT()))
            (i32.ge_u (local.get $p) (global.get $__heap)))
          (i32.and (local.get $p) (i32.const 7)))
      (then unreachable))
    (local.set $block (i32.sub (local.get $p) (i32.const 8)))
    (if (i32.ne (i32.load offset=4 (local.get $block)) (i32.const )WAT" +
        str(WASM_BLOCK_LIVE) +
        R"WAT()) (then unreachable))
    (local.set $class (i32.load (local.get $block)))
    (if (i32.or (i32.lt_u (local.get $class) (i32.const )WAT" +
        str(WASM_MIN_CLASS) +
        R"WAT()) (i32.gt_u (local.get $class) (i32.const )WAT" +
        str(WASM_MAX_CLASS) +
        R"WAT()))
      (then unreachable))
    (i32.store offset=4 (local.get $block) (i32.const )WAT" +
        str(WASM_BLOCK_FREE) +
        R"WAT())
    (local.set $head (i32.add (global.get $__free_lists) (i32.shl (local.get $class) (i32.const 2))))
    (i32.store (local.get $p) (i32.load (local.get $head)))
    (i32.store (local.get $head) (local.get $block)))
  (func $__alloc_buffer (param $count i32) (param $stride i32) (result i32)
    (if (i32.gt_u (local.get $count) (i32.div_u (i32.const )WAT" +
        str(WASM_MAX_ALLOC) +
        R"WAT() (local.get $stride)))
      (then unreachable))
    (call $__alloc (i32.mul (local.get $count) (local.get $stride))))
)WAT";
    return text;
}

std::string wasmHeapGlobals(int32_t heapBase) {
    return "  (global $__free_lists i32 (i32.const " + str(heapBase) + "))\n" +
           "  (global $__heap (mut i32) (i32.const " + str(heapBase + WASM_FREE_LIST_BYTES) + "))\n";
}

/**
 * A host's `String` as one Azora owns: a fresh length-prefixed copy. A
 * `String` is never null, so a host that answers 0 traps.
 */
// static
const std::string& WasmCodegen::rtOwnForeign() {
    static const std::string text = R"WAT(
  (func $__str_own_foreign (param $s i32) (result i32)
    (local $len i32) (local $p i32)
    (if (i32.eqz (local.get $s)) (then unreachable))
    (local.set $len (i32.load (local.get $s)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (local.get $len))))
    (i32.store (local.get $p) (local.get $len))
    (memory.copy (i32.add (local.get $p) (i32.const 4)) (i32.add (local.get $s) (i32.const 4)) (local.get $len))
    (local.get $p))
)WAT";
    return text;
}

// static
const std::string& WasmCodegen::rtConcat() {
    static const std::string text = R"WAT(
  (func $__str_concat (param $a i32) (param $b i32) (result i32)
    (local $la i32) (local $lb i32) (local $p i32)
    (local.set $la (i32.load (local.get $a)))
    (local.set $lb (i32.load (local.get $b)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (i32.add (local.get $la) (local.get $lb)))))
    (i32.store (local.get $p) (i32.add (local.get $la) (local.get $lb)))
    (memory.copy (i32.add (local.get $p) (i32.const 4)) (i32.add (local.get $a) (i32.const 4)) (local.get $la))
    (memory.copy (i32.add (local.get $p) (i32.add (i32.const 4) (local.get $la))) (i32.add (local.get $b) (i32.const 4)) (local.get $lb))
    (local.get $p))
)WAT";
    return text;
}

/** 64-bit FNV-1a over a string's bytes; the interpreter and LLVM use the same. */
// static
const std::string& WasmCodegen::rtStrHash() {
    static const std::string text = R"WAT(
  (func $__str_hash (param $s i32) (result i64)
    (local $h i64) (local $i i32) (local $n i32)
    (local.set $h (i64.const -3750763034362895579))
    (local.set $n (i32.load (local.get $s)))
    (local.set $i (i32.const 0))
    (block $d (loop $l
      (br_if $d (i32.ge_u (local.get $i) (local.get $n)))
      (local.set $h (i64.mul
        (i64.xor (local.get $h) (i64.extend_i32_u (i32.load8_u (i32.add (i32.add (local.get $s) (i32.const 4)) (local.get $i)))))
        (i64.const 1099511628211)))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    (local.get $h))
)WAT";
    return text;
}

/**
 * -1, 0 or 1: [a] before, equal to or after [b] by code point. UTF-8
 * keeps code point order byte by byte, so the first differing byte (as
 * unsigned) decides, and a proper prefix comes first.
 */
// static
const std::string& WasmCodegen::rtStrCmp() {
    static const std::string text = R"WAT(
  (func $__str_cmp (param $a i32) (param $b i32) (result i32)
    (local $la i32) (local $lb i32) (local $i i32) (local $x i32) (local $y i32)
    (local.set $la (i32.load (local.get $a)))
    (local.set $lb (i32.load (local.get $b)))
    (local.set $i (i32.const 0))
    (block $c (loop $l
      (br_if $c (i32.ge_s (local.get $i) (local.get $la)))
      (br_if $c (i32.ge_s (local.get $i) (local.get $lb)))
      (local.set $x (i32.load8_u (i32.add (i32.add (local.get $a) (i32.const 4)) (local.get $i))))
      (local.set $y (i32.load8_u (i32.add (i32.add (local.get $b) (i32.const 4)) (local.get $i))))
      (if (i32.lt_u (local.get $x) (local.get $y)) (then (return (i32.const -1))))
      (if (i32.gt_u (local.get $x) (local.get $y)) (then (return (i32.const 1))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    (if (i32.lt_s (local.get $la) (local.get $lb)) (then (return (i32.const -1))))
    (if (i32.gt_s (local.get $la) (local.get $lb)) (then (return (i32.const 1))))
    (i32.const 0))
)WAT";
    return text;
}

// static
const std::string& WasmCodegen::rtStrEq() {
    static const std::string text = R"WAT(
  (func $__str_eq (param $a i32) (param $b i32) (result i32)
    (local $la i32) (local $i i32)
    (local.set $la (i32.load (local.get $a)))
    (if (i32.ne (local.get $la) (i32.load (local.get $b))) (then (return (i32.const 0))))
    (local.set $i (i32.const 0))
    (block $c (loop $l
      (br_if $c (i32.ge_s (local.get $i) (local.get $la)))
      (if (i32.ne (i32.load8_u (i32.add (i32.add (local.get $a) (i32.const 4)) (local.get $i)))
                  (i32.load8_u (i32.add (i32.add (local.get $b) (i32.const 4)) (local.get $i))))
        (then (return (i32.const 0))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    (i32.const 1))
)WAT";
    return text;
}

// static
const std::string& WasmCodegen::rtIsCheck() {
    static const std::string text = R"WAT(
  (func $__isCheck (param $slot i32) (param $tag i32) (result i32)
    (if (result i32) (i32.eqz (local.get $slot))
      (then (i32.const 0))
      (else (call $__str_eq (i32.load (local.get $slot)) (local.get $tag)))))
)WAT";
    return text;
}

// static
const std::string& WasmCodegen::rtRepeat() {
    static const std::string text = R"WAT(
  (func $__str_repeat (param $s i32) (param $n i32) (result i32)
    (local $ls i32) (local $p i32) (local $i i32)
    ;; a negative count stops the program, as on every backend
    (if (i32.lt_s (local.get $n) (i32.const 0)) (then unreachable))
    (local.set $ls (i32.load (local.get $s)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (i32.mul (local.get $ls) (local.get $n)))))
    (i32.store (local.get $p) (i32.mul (local.get $ls) (local.get $n)))
    (local.set $i (i32.const 0))
    (block $c (loop $l
      (br_if $c (i32.ge_s (local.get $i) (local.get $n)))
      (memory.copy (i32.add (i32.add (local.get $p) (i32.const 4)) (i32.mul (local.get $i) (local.get $ls)))
                   (i32.add (local.get $s) (i32.const 4)) (local.get $ls))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    (local.get $p))
)WAT";
    return text;
}

/**
 * `x % y` for floats: the exact remainder with the sign of `x`, NaN for a
 * zero `y` or an infinite `x`. `y` is doubled up to just below `|x|`, then
 * taken off and halved back down; each subtraction is between values
 * within a factor of two of each other, so it is exact (Sterbenz).
 */
// static
const std::string& WasmCodegen::rtFmod() {
    static const std::string text = R"WAT(
  (func $__fmod (param $x f64) (param $y f64) (result f64)
    (local $r f64) (local $ay f64) (local $t f64)
    (if (i32.or (f64.ne (local.get $x) (local.get $x)) (f64.ne (local.get $y) (local.get $y)))
      (then (return (f64.add (local.get $x) (local.get $y)))))
    (if (i32.or (f64.eq (local.get $y) (f64.const 0)) (f64.eq (f64.abs (local.get $x)) (f64.const inf)))
      (then (return (f64.const nan))))
    (local.set $r (f64.abs (local.get $x)))
    (local.set $ay (f64.abs (local.get $y)))
    (if (f64.lt (local.get $r) (local.get $ay)) (then (return (local.get $x))))
    (local.set $t (local.get $ay))
    (block $up (loop $double
      (br_if $up (f64.gt (f64.mul (local.get $t) (f64.const 2)) (local.get $r)))
      (local.set $t (f64.mul (local.get $t) (f64.const 2)))
      (br $double)))
    (block $down (loop $halve
      (br_if $down (f64.lt (local.get $t) (local.get $ay)))
      (if (f64.ge (local.get $r) (local.get $t))
        (then (local.set $r (f64.sub (local.get $r) (local.get $t)))))
      (local.set $t (f64.mul (local.get $t) (f64.const 0.5)))
      (br $halve)))
    (f64.copysign (local.get $r) (local.get $x)))
)WAT";
    return text;
}

/**
 * `Cent` and `UCent` at 128 bits, in a `v128` (low half in lane 0, high in
 * lane 1): WebAssembly's integers stop at 64. Arithmetic wraps modulo
 * 2^128, division truncates toward zero and traps on zero, conversions to
 * float round once, and text is decimal.
 */
// static
const std::string& WasmCodegen::rtWide() {
    static const std::string text = R"WAT(
  (func $__w_make (param $lo i64) (param $hi i64) (result v128)
    (i64x2.replace_lane 1 (i64x2.splat (local.get $lo)) (local.get $hi)))
  (func $__w_add (param $a v128) (param $b v128) (result v128)
    (local $al i64) (local $lo i64)
    (local.set $al (i64x2.extract_lane 0 (local.get $a)))
    (local.set $lo (i64.add (local.get $al) (i64x2.extract_lane 0 (local.get $b))))
    (call $__w_make (local.get $lo)
      (i64.add (i64.add (i64x2.extract_lane 1 (local.get $a)) (i64x2.extract_lane 1 (local.get $b)))
        (i64.extend_i32_u (i64.lt_u (local.get $lo) (local.get $al))))))
  (func $__w_sub (param $a v128) (param $b v128) (result v128)
    (local $al i64) (local $bl i64)
    (local.set $al (i64x2.extract_lane 0 (local.get $a)))
    (local.set $bl (i64x2.extract_lane 0 (local.get $b)))
    (call $__w_make (i64.sub (local.get $al) (local.get $bl))
      (i64.sub (i64.sub (i64x2.extract_lane 1 (local.get $a)) (i64x2.extract_lane 1 (local.get $b)))
        (i64.extend_i32_u (i64.lt_u (local.get $al) (local.get $bl))))))
  ;; The high 64 bits of the unsigned product of two 64-bit values, from 32-bit halves.
  (func $__w_mulhi (param $a i64) (param $b i64) (result i64)
    (local $al i64) (local $ah i64) (local $bl i64) (local $bh i64)
    (local $p0 i64) (local $p1 i64) (local $p2 i64) (local $p3 i64) (local $mid i64)
    (local.set $al (i64.and (local.get $a) (i64.const 0xFFFFFFFF)))
    (local.set $ah (i64.shr_u (local.get $a) (i64.const 32)))
    (local.set $bl (i64.and (local.get $b) (i64.const 0xFFFFFFFF)))
    (local.set $bh (i64.shr_u (local.get $b) (i64.const 32)))
    (local.set $p0 (i64.mul (local.get $al) (local.get $bl)))
    (local.set $p1 (i64.mul (local.get $al) (local.get $bh)))
    (local.set $p2 (i64.mul (local.get $ah) (local.get $bl)))
    (local.set $p3 (i64.mul (local.get $ah) (local.get $bh)))
    (local.set $mid (i64.add (i64.add (i64.shr_u (local.get $p0) (i64.const 32))
        (i64.and (local.get $p1) (i64.const 0xFFFFFFFF)))
      (i64.and (local.get $p2) (i64.const 0xFFFFFFFF))))
    (i64.add (i64.add (local.get $p3) (i64.shr_u (local.get $p1) (i64.const 32)))
      (i64.add (i64.shr_u (local.get $p2) (i64.const 32)) (i64.shr_u (local.get $mid) (i64.const 32)))))
  (func $__w_mul (param $a v128) (param $b v128) (result v128)
    (local $al i64) (local $bl i64)
    (local.set $al (i64x2.extract_lane 0 (local.get $a)))
    (local.set $bl (i64x2.extract_lane 0 (local.get $b)))
    (call $__w_make (i64.mul (local.get $al) (local.get $bl))
      (i64.add (call $__w_mulhi (local.get $al) (local.get $bl))
        (i64.add (i64.mul (local.get $al) (i64x2.extract_lane 1 (local.get $b)))
          (i64.mul (i64x2.extract_lane 1 (local.get $a)) (local.get $bl))))))
  (func $__w_lt_u (param $a v128) (param $b v128) (result i32)
    (local $ah i64) (local $bh i64)
    (local.set $ah (i64x2.extract_lane 1 (local.get $a)))
    (local.set $bh (i64x2.extract_lane 1 (local.get $b)))
    (if (result i32) (i64.eq (local.get $ah) (local.get $bh))
      (then (i64.lt_u (i64x2.extract_lane 0 (local.get $a)) (i64x2.extract_lane 0 (local.get $b))))
      (else (i64.lt_u (local.get $ah) (local.get $bh)))))
  (func $__w_lt_s (param $a v128) (param $b v128) (result i32)
    (local $ah i64) (local $bh i64)
    (local.set $ah (i64x2.extract_lane 1 (local.get $a)))
    (local.set $bh (i64x2.extract_lane 1 (local.get $b)))
    (if (result i32) (i64.eq (local.get $ah) (local.get $bh))
      (then (i64.lt_u (i64x2.extract_lane 0 (local.get $a)) (i64x2.extract_lane 0 (local.get $b))))
      (else (i64.lt_s (local.get $ah) (local.get $bh)))))
  (func $__w_shl (param $a v128) (param $n i32) (result v128)
    (local $lo i64) (local $hi i64) (local $k i64)
    (if (i32.gt_u (local.get $n) (i32.const 127)) (then unreachable))
    (if (i32.eqz (local.get $n)) (then (return (local.get $a))))
    (local.set $lo (i64x2.extract_lane 0 (local.get $a)))
    (local.set $hi (i64x2.extract_lane 1 (local.get $a)))
    (local.set $k (i64.extend_i32_u (local.get $n)))
    (if (result v128) (i64.ge_u (local.get $k) (i64.const 64))
      (then (call $__w_make (i64.const 0) (i64.shl (local.get $lo) (i64.sub (local.get $k) (i64.const 64)))))
      (else (call $__w_make (i64.shl (local.get $lo) (local.get $k))
        (i64.or (i64.shl (local.get $hi) (local.get $k)) (i64.shr_u (local.get $lo) (i64.sub (i64.const 64) (local.get $k))))))))
  (func $__w_shr (param $a v128) (param $n i32) (param $signed i32) (result v128)
    (local $lo i64) (local $hi i64) (local $k i64)
    (if (i32.gt_u (local.get $n) (i32.const 127)) (then unreachable))
    (if (i32.eqz (local.get $n)) (then (return (local.get $a))))
    (local.set $lo (i64x2.extract_lane 0 (local.get $a)))
    (local.set $hi (i64x2.extract_lane 1 (local.get $a)))
    (local.set $k (i64.extend_i32_u (local.get $n)))
    (if (result v128) (i64.ge_u (local.get $k) (i64.const 64))
      (then (call $__w_make
        (if (result i64) (local.get $signed)
          (then (i64.shr_s (local.get $hi) (i64.sub (local.get $k) (i64.const 64))))
          (else (i64.shr_u (local.get $hi) (i64.sub (local.get $k) (i64.const 64)))))
        (if (result i64) (local.get $signed) (then (i64.shr_s (local.get $hi) (i64.const 63))) (else (i64.const 0)))))
      (else (call $__w_make
        (i64.or (i64.shr_u (local.get $lo) (local.get $k)) (i64.shl (local.get $hi) (i64.sub (i64.const 64) (local.get $k))))
        (if (result i64) (local.get $signed)
          (then (i64.shr_s (local.get $hi) (local.get $k)))
          (else (i64.shr_u (local.get $hi) (local.get $k))))))))
  (func $__w_bit (param $a v128) (param $i i32) (result i64)
    (if (result i64) (i32.ge_u (local.get $i) (i32.const 64))
      (then (i64.and (i64.shr_u (i64x2.extract_lane 1 (local.get $a)) (i64.extend_i32_u (i32.sub (local.get $i) (i32.const 64)))) (i64.const 1)))
      (else (i64.and (i64.shr_u (i64x2.extract_lane 0 (local.get $a)) (i64.extend_i32_u (local.get $i))) (i64.const 1)))))
  ;; Unsigned division by shifting and subtracting, one bit of the quotient a step.
  ;; A remainder past 2^127 shifts out its top bit: it is then past the divisor too.
  (func $__w_divu (param $a v128) (param $b v128) (param $rem i32) (result v128)
    (local $q v128) (local $r v128) (local $i i32) (local $top i64)
    (if (i64x2.all_true (i64x2.eq (local.get $b) (v128.const i64x2 0 0))) (then unreachable))
    (local.set $q (v128.const i64x2 0 0))
    (local.set $r (v128.const i64x2 0 0))
    (local.set $i (i32.const 127))
    (loop $l
      (local.set $top (i64.shr_u (i64x2.extract_lane 1 (local.get $r)) (i64.const 63)))
      (local.set $r (v128.or (call $__w_shl (local.get $r) (i32.const 1))
        (call $__w_make (call $__w_bit (local.get $a) (local.get $i)) (i64.const 0))))
      (if (i32.or (i32.wrap_i64 (local.get $top)) (i32.eqz (call $__w_lt_u (local.get $r) (local.get $b))))
        (then
          (local.set $r (call $__w_sub (local.get $r) (local.get $b)))
          (local.set $q (v128.or (local.get $q) (call $__w_shl (v128.const i64x2 1 0) (local.get $i))))))
      (local.set $i (i32.sub (local.get $i) (i32.const 1)))
      (br_if $l (i32.ge_s (local.get $i) (i32.const 0))))
    (if (result v128) (local.get $rem) (then (local.get $r)) (else (local.get $q))))
  ;; Signed division truncates toward zero; the remainder takes the dividend's sign.
  (func $__w_div (param $a v128) (param $b v128) (param $signed i32) (param $rem i32) (result v128)
    (local $na i32) (local $nb i32) (local $res v128)
    (if (i32.eqz (local.get $signed)) (then (return (call $__w_divu (local.get $a) (local.get $b) (local.get $rem)))))
    (local.set $na (i64.lt_s (i64x2.extract_lane 1 (local.get $a)) (i64.const 0)))
    (local.set $nb (i64.lt_s (i64x2.extract_lane 1 (local.get $b)) (i64.const 0)))
    (local.set $res (call $__w_divu
      (if (result v128) (local.get $na) (then (call $__w_sub (v128.const i64x2 0 0) (local.get $a))) (else (local.get $a)))
      (if (result v128) (local.get $nb) (then (call $__w_sub (v128.const i64x2 0 0) (local.get $b))) (else (local.get $b)))
      (local.get $rem)))
    (if (result v128)
      (if (result i32) (local.get $rem) (then (local.get $na)) (else (i32.xor (local.get $na) (local.get $nb))))
      (then (call $__w_sub (v128.const i64x2 0 0) (local.get $res)))
      (else (local.get $res))))
  (func $__w_from_i64 (param $x i64) (param $signed i32) (result v128)
    (call $__w_make (local.get $x)
      (if (result i64) (local.get $signed) (then (i64.shr_s (local.get $x) (i64.const 63))) (else (i64.const 0)))))
  ;; A float truncated toward zero: the high half, then what is left below it.
  (func $__w_from_f64 (param $x f64) (result v128)
    (local $t f64) (local $hi f64)
    (if (f64.ne (local.get $x) (local.get $x)) (then (return (v128.const i64x2 0 0))))
    (local.set $t (f64.trunc (local.get $x)))
    (local.set $hi (f64.floor (f64.div (local.get $t) (f64.const 0x1p64))))
    (call $__w_make
      (i64.trunc_sat_f64_u (f64.sub (local.get $t) (f64.mul (local.get $hi) (f64.const 0x1p64))))
      (i64.trunc_sat_f64_s (local.get $hi))))
  ;; The top 64 bits of a magnitude past 64 bits, the bits shifted out kept as one sticky
  ;; bit, so the single rounding of the conversion is the correct one.
  (func $__w_top64 (param $a v128) (param $n i64) (result i64)
    (local $lo i64)
    (local.set $lo (i64x2.extract_lane 0 (local.get $a)))
    (i64.or (i64x2.extract_lane 0 (call $__w_shr (local.get $a) (i32.wrap_i64 (local.get $n)) (i32.const 0)))
      (if (result i64) (i64.eq (local.get $n) (i64.const 64))
        (then (i64.extend_i32_u (i64.ne (local.get $lo) (i64.const 0))))
        (else (i64.extend_i32_u (i64.ne (i64.and (local.get $lo) (i64.sub (i64.shl (i64.const 1) (local.get $n)) (i64.const 1))) (i64.const 0)))))))
  (func $__w_to_f64u (param $a v128) (result f64)
    (local $hi i64) (local $n i64)
    (local.set $hi (i64x2.extract_lane 1 (local.get $a)))
    (if (i64.eqz (local.get $hi)) (then (return (f64.convert_i64_u (i64x2.extract_lane 0 (local.get $a))))))
    (local.set $n (i64.sub (i64.const 64) (i64.clz (local.get $hi))))
    (f64.mul (f64.convert_i64_u (call $__w_top64 (local.get $a) (local.get $n)))
      (f64.reinterpret_i64 (i64.shl (i64.add (i64.const 1023) (local.get $n)) (i64.const 52)))))
  (func $__w_to_f64 (param $a v128) (param $signed i32) (result f64)
    (if (result f64) (i32.and (local.get $signed) (i64.lt_s (i64x2.extract_lane 1 (local.get $a)) (i64.const 0)))
      (then (f64.neg (call $__w_to_f64u (call $__w_sub (v128.const i64x2 0 0) (local.get $a)))))
      (else (call $__w_to_f64u (local.get $a)))))
  (func $__w_to_f32u (param $a v128) (result f32)
    (local $hi i64) (local $n i64)
    (local.set $hi (i64x2.extract_lane 1 (local.get $a)))
    (if (i64.eqz (local.get $hi)) (then (return (f32.convert_i64_u (i64x2.extract_lane 0 (local.get $a))))))
    (local.set $n (i64.sub (i64.const 64) (i64.clz (local.get $hi))))
    (f32.mul (f32.convert_i64_u (call $__w_top64 (local.get $a) (local.get $n)))
      (f32.reinterpret_i32 (i32.shl (i32.add (i32.const 127) (i32.wrap_i64 (local.get $n))) (i32.const 23)))))
  (func $__w_to_f32 (param $a v128) (param $signed i32) (result f32)
    (if (result f32) (i32.and (local.get $signed) (i64.lt_s (i64x2.extract_lane 1 (local.get $a)) (i64.const 0)))
      (then (f32.neg (call $__w_to_f32u (call $__w_sub (v128.const i64x2 0 0) (local.get $a)))))
      (else (call $__w_to_f32u (local.get $a)))))
  ;; A magnitude divided by ten, by long division over its four 32-bit limbs.
  (func $__w_div10 (param $a v128) (result v128)
    (local $lo i64) (local $hi i64) (local $cur i64) (local $q3 i64) (local $q2 i64) (local $q1 i64) (local $q0 i64)
    (local.set $lo (i64x2.extract_lane 0 (local.get $a)))
    (local.set $hi (i64x2.extract_lane 1 (local.get $a)))
    (local.set $cur (i64.shr_u (local.get $hi) (i64.const 32)))
    (local.set $q3 (i64.div_u (local.get $cur) (i64.const 10)))
    (local.set $cur (i64.or (i64.shl (i64.rem_u (local.get $cur) (i64.const 10)) (i64.const 32)) (i64.and (local.get $hi) (i64.const 0xFFFFFFFF))))
    (local.set $q2 (i64.div_u (local.get $cur) (i64.const 10)))
    (local.set $cur (i64.or (i64.shl (i64.rem_u (local.get $cur) (i64.const 10)) (i64.const 32)) (i64.shr_u (local.get $lo) (i64.const 32))))
    (local.set $q1 (i64.div_u (local.get $cur) (i64.const 10)))
    (local.set $cur (i64.or (i64.shl (i64.rem_u (local.get $cur) (i64.const 10)) (i64.const 32)) (i64.and (local.get $lo) (i64.const 0xFFFFFFFF))))
    (local.set $q0 (i64.div_u (local.get $cur) (i64.const 10)))
    (call $__w_make (i64.or (i64.shl (local.get $q1) (i64.const 32)) (local.get $q0))
      (i64.or (i64.shl (local.get $q3) (i64.const 32)) (local.get $q2))))
  ;; Decimal text: the digits counted, then written right to left.
  (func $__w_to_str (param $a v128) (param $signed i32) (result i32)
    (local $neg i32) (local $m v128) (local $q v128) (local $count i32) (local $len i32) (local $p i32) (local $i i32)
    (local.set $neg (i32.and (local.get $signed) (i64.lt_s (i64x2.extract_lane 1 (local.get $a)) (i64.const 0))))
    (local.set $m (if (result v128) (local.get $neg)
      (then (call $__w_sub (v128.const i64x2 0 0) (local.get $a))) (else (local.get $a))))
    (local.set $q (local.get $m))
    (local.set $count (i32.const 0))
    (loop $c
      (local.set $q (call $__w_div10 (local.get $q)))
      (local.set $count (i32.add (local.get $count) (i32.const 1)))
      (br_if $c (i32.eqz (i64x2.all_true (i64x2.eq (local.get $q) (v128.const i64x2 0 0))))))
    (local.set $len (i32.add (local.get $count) (local.get $neg)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (local.get $len))))
    (i32.store (local.get $p) (local.get $len))
    (if (local.get $neg) (then (i32.store8 offset=4 (local.get $p) (i32.const 45))))
    (local.set $i (i32.add (i32.add (local.get $p) (i32.const 4)) (local.get $len)))
    (local.set $q (local.get $m))
    (loop $w
      (local.set $i (i32.sub (local.get $i) (i32.const 1)))
      (local.set $m (call $__w_div10 (local.get $q)))
      (i32.store8 (local.get $i) (i32.add (i32.const 48)
        (i32.wrap_i64 (i64.sub (i64x2.extract_lane 0 (local.get $q)) (i64.mul (i64x2.extract_lane 0 (local.get $m)) (i64.const 10))))))
      (local.set $q (local.get $m))
      (br_if $w (i32.eqz (i64x2.all_true (i64x2.eq (local.get $q) (v128.const i64x2 0 0))))))
    (local.get $p))
  ;; Sixteen bytes in a cell, for an erased slot or an optional to point at.
  (func $__w_box (param $a v128) (result i32)
    (local $p i32)
    (local.set $p (call $__alloc (i32.const 16)))
    (v128.store (local.get $p) (local.get $a))
    (local.get $p))
)WAT";
    return text;
}

// static
const std::string& WasmCodegen::rtIntToStr() {
    static const std::string text = R"WAT(
  (func $__int_to_str (param $n i32) (result i32)
    (local $neg i32) (local $len i32) (local $x i32) (local $p i32) (local $i i32)
    (if (i32.eqz (local.get $n))
      (then
        (local.set $p (call $__alloc (i32.const 5)))
        (i32.store (local.get $p) (i32.const 1))
        (i32.store8 (i32.add (local.get $p) (i32.const 4)) (i32.const 48))
        (return (local.get $p))))
    (local.set $neg (i32.lt_s (local.get $n) (i32.const 0)))
    (local.set $x (if (result i32) (local.get $neg) (then (i32.sub (i32.const 0) (local.get $n))) (else (local.get $n))))
    (local.set $len (i32.const 0))
    (local.set $i (local.get $x))
    (block $c (loop $l
      (br_if $c (i32.eqz (local.get $i)))
      (local.set $len (i32.add (local.get $len) (i32.const 1)))
      (local.set $i (i32.div_u (local.get $i) (i32.const 10)))
      (br $l)))
    (local.set $len (i32.add (local.get $len) (local.get $neg)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (local.get $len))))
    (i32.store (local.get $p) (local.get $len))
    (local.set $i (i32.sub (local.get $len) (i32.const 1)))
    (block $c2 (loop $l2
      (br_if $c2 (i32.eqz (local.get $x)))
      (i32.store8 (i32.add (i32.add (local.get $p) (i32.const 4)) (local.get $i))
                  (i32.add (i32.rem_u (local.get $x) (i32.const 10)) (i32.const 48)))
      (local.set $x (i32.div_u (local.get $x) (i32.const 10)))
      (local.set $i (i32.sub (local.get $i) (i32.const 1)))
      (br $l2)))
    (if (local.get $neg) (then (i32.store8 (i32.add (local.get $p) (i32.const 4)) (i32.const 45))))
    (local.get $p))
)WAT";
    return text;
}

/**
 * `__long_to_str` and `__ulong_to_str` - the same decimal conversion as
 * rtIntToStr() in 64-bit arithmetic, so a `Long` interpolates to its full
 * value rather than being truncated through i32. Both write the digits of a
 * magnitude read as unsigned: a `ULong` past `Long.MAX` keeps its value, and
 * `Long.MIN`'s magnitude is the same bits.
 */
// static
const std::string& WasmCodegen::rtLongToStr() {
    static const std::string text = R"WAT(
  (func $__digits_to_str (param $x i64) (param $neg i32) (result i32)
    (local $len i32) (local $y i64) (local $p i32) (local $i i32)
    (if (i64.eqz (local.get $x))
      (then
        (local.set $p (call $__alloc (i32.const 5)))
        (i32.store (local.get $p) (i32.const 1))
        (i32.store8 (i32.add (local.get $p) (i32.const 4)) (i32.const 48))
        (return (local.get $p))))
    (local.set $len (i32.const 0))
    (local.set $y (local.get $x))
    (block $c (loop $l
      (br_if $c (i64.eqz (local.get $y)))
      (local.set $len (i32.add (local.get $len) (i32.const 1)))
      (local.set $y (i64.div_u (local.get $y) (i64.const 10)))
      (br $l)))
    (local.set $len (i32.add (local.get $len) (local.get $neg)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (local.get $len))))
    (i32.store (local.get $p) (local.get $len))
    (local.set $i (i32.sub (local.get $len) (i32.const 1)))
    (local.set $y (local.get $x))
    (block $c2 (loop $l2
      (br_if $c2 (i64.eqz (local.get $y)))
      (i32.store8 (i32.add (i32.add (local.get $p) (i32.const 4)) (local.get $i))
                  (i32.wrap_i64 (i64.add (i64.rem_u (local.get $y) (i64.const 10)) (i64.const 48))))
      (local.set $y (i64.div_u (local.get $y) (i64.const 10)))
      (local.set $i (i32.sub (local.get $i) (i32.const 1)))
      (br $l2)))
    (if (local.get $neg) (then (i32.store8 (i32.add (local.get $p) (i32.const 4)) (i32.const 45))))
    (local.get $p))
  (func $__long_to_str (param $n i64) (result i32)
    (if (result i32) (i64.lt_s (local.get $n) (i64.const 0))
      (then (call $__digits_to_str (i64.sub (i64.const 0) (local.get $n)) (i32.const 1)))
      (else (call $__digits_to_str (local.get $n) (i32.const 0)))))
  (func $__ulong_to_str (param $n i64) (result i32)
    (call $__digits_to_str (local.get $n) (i32.const 0)))
)WAT";
    return text;
}

/**
 * `__double_to_str` - decimal rendering of an f64, matching the interpreter and
 * LLVM: an integral value keeps its `.0`, anything else prints its fractional
 * digits.
 *
 * The integer part is emitted with the same itoa as rtLongToStr(); the
 * fraction is taken to a fixed number of digits with trailing zeros trimmed,
 * which covers the values a program prints without needing a shortest
 * round-trip algorithm in WAT.
 */
// static
const std::string& WasmCodegen::rtRealToStr() {
    static const std::string text = R"WAT(
  (func $__double_to_str (param $v f64) (result i32)
    (local $neg i32) (local $ip i64) (local $frac f64) (local $fd i64)
    (local $p i32) (local $q i32) (local $len i32) (local $i i32) (local $x i64)
    (local.set $neg (f64.lt (local.get $v) (f64.const 0)))
    (local.set $v (f64.abs (local.get $v)))
    (local.set $ip (i64.trunc_f64_u (local.get $v)))
    (local.set $frac (f64.sub (local.get $v) (f64.convert_i64_u (local.get $ip))))
    ;; fifteen fractional digits, rounded, then trailing zeros trimmed below -
    ;; enough to show the difference between the default and vha math tiers
    (local.set $fd (i64.trunc_f64_u (f64.nearest (f64.mul (local.get $frac) (f64.const 1000000000000000)))))
    (if (i64.ge_u (local.get $fd) (i64.const 1000000000000000))
      (then
        (local.set $fd (i64.const 0))
        (local.set $ip (i64.add (local.get $ip) (i64.const 1)))))
    ;; integer part digit count
    (local.set $len (i32.const 0))
    (local.set $x (local.get $ip))
    (if (i64.eqz (local.get $x)) (then (local.set $len (i32.const 1))))
    (block $c (loop $l
      (br_if $c (i64.eqz (local.get $x)))
      (local.set $len (i32.add (local.get $len) (i32.const 1)))
      (local.set $x (i64.div_u (local.get $x) (i64.const 10)))
      (br $l)))
    ;; 20 integer digits + '.' + 15 fraction digits + sign, plus the length word
    (local.set $p (call $__alloc (i32.const 44)))
    (local.set $q (i32.add (local.get $p) (i32.const 4)))
    (local.set $i (i32.const 0))
    (if (local.get $neg)
      (then
        (i32.store8 (local.get $q) (i32.const 45))
        (local.set $q (i32.add (local.get $q) (i32.const 1)))
        (local.set $i (i32.const 1))))
    ;; integer digits, written back to front
    (local.set $x (local.get $ip))
    (local.set $i (i32.add (local.get $i) (local.get $len)))
    (local.set $len (i32.sub (local.get $len) (i32.const 1)))
    (block $c2 (loop $l2
      (i32.store8 (i32.add (local.get $q) (local.get $len))
                  (i32.wrap_i64 (i64.add (i64.rem_u (local.get $x) (i64.const 10)) (i64.const 48))))
      (local.set $x (i64.div_u (local.get $x) (i64.const 10)))
      (local.set $len (i32.sub (local.get $len) (i32.const 1)))
      (br_if $l2 (i32.ge_s (local.get $len) (i32.const 0)))
      (br $c2)))
    (local.set $q (i32.add (local.get $p) (i32.add (i32.const 4) (local.get $i))))
    (i32.store8 (local.get $q) (i32.const 46))
    (local.set $q (i32.add (local.get $q) (i32.const 1)))
    (local.set $i (i32.add (local.get $i) (i32.const 1)))
    ;; trim trailing zeros, but always keep one fractional digit
    (block $c3 (loop $l3
      (br_if $c3 (i64.eqz (local.get $fd)))
      (br_if $c3 (i64.ne (i64.rem_u (local.get $fd) (i64.const 10)) (i64.const 0)))
      (local.set $fd (i64.div_u (local.get $fd) (i64.const 10)))
      (br $l3)))
    (local.set $len (i32.const 0))
    (local.set $x (local.get $fd))
    (if (i64.eqz (local.get $x)) (then (local.set $len (i32.const 1))))
    (block $c4 (loop $l4
      (br_if $c4 (i64.eqz (local.get $x)))
      (local.set $len (i32.add (local.get $len) (i32.const 1)))
      (local.set $x (i64.div_u (local.get $x) (i64.const 10)))
      (br $l4)))
    (local.set $x (local.get $fd))
    (local.set $i (i32.add (local.get $i) (local.get $len)))
    (local.set $len (i32.sub (local.get $len) (i32.const 1)))
    (block $c5 (loop $l5
      (i32.store8 (i32.add (local.get $q) (local.get $len))
                  (i32.wrap_i64 (i64.add (i64.rem_u (local.get $x) (i64.const 10)) (i64.const 48))))
      (local.set $x (i64.div_u (local.get $x) (i64.const 10)))
      (local.set $len (i32.sub (local.get $len) (i32.const 1)))
      (br_if $l5 (i32.ge_s (local.get $len) (i32.const 0)))
      (br $c5)))
    (i32.store (local.get $p) (local.get $i))
    (local.get $p))
)WAT";
    return text;
}

/**
 * Software `sin`/`cos` for WebAssembly, which has no opcode for either.
 *
 * `x` is reduced to `r` in `[-pi/4, pi/4]` by subtracting a whole multiple of
 * `pi/2`, split Cody-Waite style into a high and low part so the subtraction
 * stays exact for the arguments a program realistically passes. The quadrant
 * `n mod 4` then selects between the sine and cosine polynomials and their
 * signs. Both polynomials are the odd/even Taylor series to the term beyond
 * which `f64` cannot represent a difference over this interval.
 */
// static
const std::string& WasmCodegen::rtTrig() {
    static const std::string text = R"WAT(
  (func $rt.sin_poly (param $r f64) (result f64)
    (local $z f64)
    (local.set $z (f64.mul (local.get $r) (local.get $r)))
    (f64.mul (local.get $r)
      (f64.add (f64.const 1)
        (f64.mul (local.get $z)
          (f64.add (f64.const -0.16666666666666666)
            (f64.mul (local.get $z)
              (f64.add (f64.const 0.008333333333333333)
                (f64.mul (local.get $z)
                  (f64.add (f64.const -0.0001984126984126984)
                    (f64.mul (local.get $z)
                      (f64.add (f64.const 0.0000027557319223985893)
                        (f64.mul (local.get $z) (f64.const -0.000000025052108385441718)))))))))))))
  (func $rt.cos_poly (param $r f64) (result f64)
    (local $z f64)
    (local.set $z (f64.mul (local.get $r) (local.get $r)))
    (f64.add (f64.const 1)
      (f64.mul (local.get $z)
        (f64.add (f64.const -0.5)
          (f64.mul (local.get $z)
            (f64.add (f64.const 0.041666666666666664)
              (f64.mul (local.get $z)
                (f64.add (f64.const -0.001388888888888889)
                  (f64.mul (local.get $z)
                    (f64.add (f64.const 0.0000248015873015873)
                      (f64.mul (local.get $z)
                        (f64.add (f64.const -0.00000027557319223985893)
                          (f64.mul (local.get $z) (f64.const 0.0000000020876756987868098))))))))))))))
  ;; quadrant dispatch shared by sin and cos; $k offsets the quadrant (cos = sin + 1)
  (func $rt.trig (param $x f64) (param $k i32) (result f64)
    (local $n f64) (local $r f64) (local $q i32)
    (local.set $n (f64.nearest (f64.mul (local.get $x) (f64.const 0.6366197723675814))))
    ;; three-part pi/2 (fdlibm's split): the parts must SUM to pi/2 to within the
    ;; final precision - a low part that is merely small leaves exactly that much
    ;; error in every result, which is far larger than any polynomial truncation.
    (local.set $r (f64.sub (local.get $x) (f64.mul (local.get $n) (f64.const 1.5707963267341256))))
    (local.set $r (f64.sub (local.get $r) (f64.mul (local.get $n) (f64.const 0.0000000000607710050650619224932))))
    (local.set $r (f64.sub (local.get $r) (f64.mul (local.get $n) (f64.const 0.00000000000000000000202226624879595063154))))
    (local.set $q (i32.and (i32.add (i32.trunc_f64_s (local.get $n)) (local.get $k)) (i32.const 3)))
    (if (result f64) (i32.eq (local.get $q) (i32.const 0))
      (then (call $rt.sin_poly (local.get $r)))
      (else (if (result f64) (i32.eq (local.get $q) (i32.const 1))
        (then (call $rt.cos_poly (local.get $r)))
        (else (if (result f64) (i32.eq (local.get $q) (i32.const 2))
          (then (f64.neg (call $rt.sin_poly (local.get $r))))
          (else (f64.neg (call $rt.cos_poly (local.get $r)))))))))) 
  (func $rt.soft_sin (param $x f64) (result f64)
    (call $rt.trig (local.get $x) (i32.const 0)))
  (func $rt.soft_cos (param $x f64) (result f64)
    (call $rt.trig (local.get $x) (i32.const 1)))
)WAT";
    return text;
}

/**
 * Software `exp`/`log` for WebAssembly, and the functions built from them.
 *
 * `log` splits the operand into `2^k * m` by reading the f64 exponent field
 * directly, then evaluates `log(m)` on the narrow interval `[sqrt(1/2), sqrt(2)]`
 * with the atanh series, which converges fast enough there to stay well inside
 * this tier's accuracy. `exp` reduces by `k = round(x/ln2)` and evaluates the
 * remainder's Taylor series, reassembling `2^k` by constructing the exponent
 * bits. `pow` is `exp(y*log(x))`; the rest are one identity each.
 */
// static
const std::string& WasmCodegen::rtExplog() {
    static const std::string text = R"WAT(
  (func $rt.soft_log (param $x f64) (result f64)
    (local $bits i64) (local $k i32) (local $m f64) (local $s f64) (local $z f64)
    (if (f64.le (local.get $x) (f64.const 0))
      (then (return (f64.div (f64.const -1) (f64.const 0)))))
    (local.set $bits (i64.reinterpret_f64 (local.get $x)))
    (local.set $k (i32.sub (i32.wrap_i64 (i64.and (i64.shr_u (local.get $bits) (i64.const 52)) (i64.const 2047))) (i32.const 1023)))
    ;; mantissa back into [1, 2)
    (local.set $m (f64.reinterpret_i64
      (i64.or (i64.and (local.get $bits) (i64.const 4503599627370495))
              (i64.const 4607182418800017408))))
    ;; shift to [sqrt(1/2), sqrt(2)) so the series converges quickly
    (if (f64.gt (local.get $m) (f64.const 1.4142135623730951))
      (then
        (local.set $m (f64.mul (local.get $m) (f64.const 0.5)))
        (local.set $k (i32.add (local.get $k) (i32.const 1)))))
    (local.set $s (f64.div (f64.sub (local.get $m) (f64.const 1)) (f64.add (local.get $m) (f64.const 1))))
    (local.set $z (f64.mul (local.get $s) (local.get $s)))
    (f64.add
      (f64.mul (f64.convert_i32_s (local.get $k)) (f64.const 0.6931471805599453))
      (f64.mul (f64.const 2)
        (f64.mul (local.get $s)
          (f64.add (f64.const 1)
            (f64.mul (local.get $z)
              (f64.add (f64.const 0.3333333333333333)
                (f64.mul (local.get $z)
                  (f64.add (f64.const 0.2)
                    (f64.mul (local.get $z)
                      (f64.add (f64.const 0.14285714285714285)
                        (f64.mul (local.get $z)
                          (f64.add (f64.const 0.1111111111111111)
                            (f64.mul (local.get $z)
                              (f64.add (f64.const 0.09090909090909091)
                                (f64.mul (local.get $z) (f64.const 0.07692307692307693)))))))))))))))))
  (func $rt.soft_exp (param $x f64) (result f64)
    (local $k f64) (local $r f64) (local $sum f64) (local $term f64) (local $i i32) (local $ki i32)
    (if (f64.gt (local.get $x) (f64.const 709.78))
      (then (return (f64.div (f64.const 1) (f64.const 0)))))
    (if (f64.lt (local.get $x) (f64.const -745.2))
      (then (return (f64.const 0))))
    (local.set $k (f64.nearest (f64.mul (local.get $x) (f64.const 1.4426950408889634))))
    (local.set $r (f64.sub (local.get $x) (f64.mul (local.get $k) (f64.const 0.6931471805599453))))
    (local.set $sum (f64.const 1))
    (local.set $term (f64.const 1))
    (local.set $i (i32.const 1))
    (block $c (loop $l
      (br_if $c (i32.gt_s (local.get $i) (i32.const 16)))
      (local.set $term (f64.div (f64.mul (local.get $term) (local.get $r)) (f64.convert_i32_s (local.get $i))))
      (local.set $sum (f64.add (local.get $sum) (local.get $term)))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    ;; multiply by 2^k by building the exponent field directly
    (local.set $ki (i32.trunc_f64_s (local.get $k)))
    (f64.mul (local.get $sum)
      (f64.reinterpret_i64 (i64.shl (i64.extend_i32_s (i32.add (local.get $ki) (i32.const 1023))) (i64.const 52)))))
  (func $rt.soft_log2 (param $x f64) (result f64)
    (f64.mul (call $rt.soft_log (local.get $x)) (f64.const 1.4426950408889634)))
  (func $rt.soft_log10 (param $x f64) (result f64)
    (f64.mul (call $rt.soft_log (local.get $x)) (f64.const 0.4342944819032518)))
  (func $rt.soft_exp2 (param $x f64) (result f64)
    (call $rt.soft_exp (f64.mul (local.get $x) (f64.const 0.6931471805599453))))
  (func $rt.soft_tan (param $x f64) (result f64)
    (f64.div (call $rt.soft_sin (local.get $x)) (call $rt.soft_cos (local.get $x))))
  (func $rt.soft_sinh (param $x f64) (result f64)
    (f64.mul (f64.const 0.5) (f64.sub (call $rt.soft_exp (local.get $x)) (call $rt.soft_exp (f64.neg (local.get $x))))))
  (func $rt.soft_cosh (param $x f64) (result f64)
    (f64.mul (f64.const 0.5) (f64.add (call $rt.soft_exp (local.get $x)) (call $rt.soft_exp (f64.neg (local.get $x))))))
  (func $rt.soft_tanh (param $x f64) (result f64)
    (f64.div (call $rt.soft_sinh (local.get $x)) (call $rt.soft_cosh (local.get $x))))
  (func $rt.soft_cbrt (param $x f64) (result f64)
    (local $neg i32) (local $y f64) (local $i i32)
    (if (f64.eq (local.get $x) (f64.const 0)) (then (return (f64.const 0))))
    (local.set $neg (f64.lt (local.get $x) (f64.const 0)))
    (local.set $x (f64.abs (local.get $x)))
    (local.set $y (call $rt.soft_exp (f64.mul (call $rt.soft_log (local.get $x)) (f64.const 0.3333333333333333))))
    ;; two Newton steps clean up the exp/log round trip
    (local.set $i (i32.const 0))
    (block $c (loop $l
      (br_if $c (i32.ge_s (local.get $i) (i32.const 2)))
      (local.set $y (f64.div
        (f64.add (f64.mul (f64.const 2) (local.get $y)) (f64.div (local.get $x) (f64.mul (local.get $y) (local.get $y))))
        (f64.const 3)))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $l)))
    (if (result f64) (local.get $neg) (then (f64.neg (local.get $y))) (else (local.get $y))))
)WAT";
    return text;
}

/**
 * The remaining Wasm software math: inverse trigonometry, `pow` and `hypot`.
 *
 * `atan` reduces its argument twice - reciprocal for `|x| > 1`, then the
 * half-angle identity - so the series only ever runs on `[0, tan(pi/8)]`, where
 * it converges quickly. `asin`/`acos` come from `atan` by the standard
 * identities, `pow` is `exp(y*log x)` with the integer-exponent sign cases
 * handled directly, and `hypot` scales by the larger operand so `x*x` cannot
 * overflow for values whose hypotenuse is representable.
 */
// static
const std::string& WasmCodegen::rtInvtrig() {
    static const std::string text = R"WAT(
  (func $rt.atan_core (param $x f64) (result f64)
    (local $z f64) (local $s f64)
    (local.set $z (f64.mul (local.get $x) (local.get $x)))
    (f64.mul (local.get $x)
      (f64.add (f64.const 1)
        (f64.mul (local.get $z)
          (f64.add (f64.const -0.3333333333333333)
            (f64.mul (local.get $z)
              (f64.add (f64.const 0.2)
                (f64.mul (local.get $z)
                  (f64.add (f64.const -0.14285714285714285)
                    (f64.mul (local.get $z)
                      (f64.add (f64.const 0.1111111111111111)
                        (f64.mul (local.get $z)
                          (f64.add (f64.const -0.09090909090909091)
                            (f64.mul (local.get $z)
                              (f64.add (f64.const 0.07692307692307693)
                                (f64.mul (local.get $z) (f64.const -0.06666666666666667)))))))))))))))))
  (func $rt.soft_atan (param $x f64) (result f64)
    (local $neg i32) (local $inv i32) (local $half i32) (local $r f64)
    (local.set $neg (f64.lt (local.get $x) (f64.const 0)))
    (local.set $x (f64.abs (local.get $x)))
    (local.set $inv (f64.gt (local.get $x) (f64.const 1)))
    (if (local.get $inv) (then (local.set $x (f64.div (f64.const 1) (local.get $x)))))
    ;; half-angle once more: atan(x) = 2*atan(x / (1 + sqrt(1+x^2)))
    (local.set $half (f64.gt (local.get $x) (f64.const 0.41421356237309503)))
    (if (local.get $half)
      (then (local.set $x (f64.div (local.get $x)
              (f64.add (f64.const 1) (f64.sqrt (f64.add (f64.const 1) (f64.mul (local.get $x) (local.get $x))))))))) 
    (local.set $r (call $rt.atan_core (local.get $x)))
    (if (local.get $half) (then (local.set $r (f64.mul (local.get $r) (f64.const 2)))))
    (if (local.get $inv) (then (local.set $r (f64.sub (f64.const 1.5707963267948966) (local.get $r)))))
    (if (result f64) (local.get $neg) (then (f64.neg (local.get $r))) (else (local.get $r))))
  (func $rt.soft_asin (param $x f64) (result f64)
    (if (f64.ge (f64.abs (local.get $x)) (f64.const 1))
      (then (return (f64.mul (f64.const 1.5707963267948966)
        (if (result f64) (f64.lt (local.get $x) (f64.const 0)) (then (f64.const -1)) (else (f64.const 1)))))))
    (call $rt.soft_atan (f64.div (local.get $x)
      (f64.sqrt (f64.sub (f64.const 1) (f64.mul (local.get $x) (local.get $x)))))))
  (func $rt.soft_acos (param $x f64) (result f64)
    (f64.sub (f64.const 1.5707963267948966) (call $rt.soft_asin (local.get $x))))
  (func $rt.soft_atan2 (param $y f64) (param $x f64) (result f64)
    (if (f64.gt (local.get $x) (f64.const 0))
      (then (return (call $rt.soft_atan (f64.div (local.get $y) (local.get $x))))))
    (if (f64.lt (local.get $x) (f64.const 0))
      (then
        (if (f64.ge (local.get $y) (f64.const 0))
          (then (return (f64.add (call $rt.soft_atan (f64.div (local.get $y) (local.get $x))) (f64.const 3.141592653589793))))
          (else (return (f64.sub (call $rt.soft_atan (f64.div (local.get $y) (local.get $x))) (f64.const 3.141592653589793)))))))
    ;; x == 0
    (if (f64.gt (local.get $y) (f64.const 0)) (then (return (f64.const 1.5707963267948966))))
    (if (f64.lt (local.get $y) (f64.const 0)) (then (return (f64.const -1.5707963267948966))))
    (f64.const 0))
  (func $rt.soft_hypot (param $x f64) (param $y f64) (result f64)
    (local $m f64) (local $r f64)
    (local.set $x (f64.abs (local.get $x)))
    (local.set $y (f64.abs (local.get $y)))
    (local.set $m (f64.max (local.get $x) (local.get $y)))
    (if (f64.eq (local.get $m) (f64.const 0)) (then (return (f64.const 0))))
    (local.set $r (f64.div (f64.min (local.get $x) (local.get $y)) (local.get $m)))
    (f64.mul (local.get $m) (f64.sqrt (f64.add (f64.const 1) (f64.mul (local.get $r) (local.get $r))))))
  (func $rt.soft_pow (param $x f64) (param $y f64) (result f64)
    (local $n f64) (local $odd i32)
    (if (f64.eq (local.get $y) (f64.const 0)) (then (return (f64.const 1))))
    (if (f64.eq (local.get $x) (f64.const 0)) (then (return (f64.const 0))))
    (if (f64.gt (local.get $x) (f64.const 0))
      (then (return (call $rt.soft_exp (f64.mul (local.get $y) (call $rt.soft_log (local.get $x)))))))
    ;; negative base is real only for an integer exponent; the sign follows its parity
    (local.set $n (f64.nearest (local.get $y)))
    (if (f64.ne (local.get $n) (local.get $y))
      (then (return (f64.div (f64.const 0) (f64.const 0)))))
    (local.set $odd (i32.and (i32.trunc_f64_s (local.get $n)) (i32.const 1)))
    (local.set $n (call $rt.soft_exp (f64.mul (local.get $y) (call $rt.soft_log (f64.neg (local.get $x))))))
    (if (result f64) (local.get $odd) (then (f64.neg (local.get $n))) (else (local.get $n))))
)WAT";
    return text;
}

/**
 * The `vha` trigonometry: the same reduction as rtTrig() with the series
 * carried two terms further, to where an `f64` can no longer tell the
 * difference over the reduced interval.
 *
 * `sin` stops earlier because the terms it drops are invisible at float
 * precision and cost real time in a loop; `vha::sin` pays for them.
 */
// static
const std::string& WasmCodegen::rtVhaTrig() {
    static const std::string text = R"WAT(
  (func $rt.vha_sin_poly (param $r f64) (result f64)
    (local $z f64)
    (local.set $z (f64.mul (local.get $r) (local.get $r)))
    (f64.mul (local.get $r) (f64.add (f64.const 1) (f64.mul (local.get $z) (f64.add (f64.const -0.16666666666666666) (f64.mul (local.get $z) (f64.add (f64.const 0.008333333333333333) (f64.mul (local.get $z) (f64.add (f64.const -0.0001984126984126984) (f64.mul (local.get $z) (f64.add (f64.const 0.0000027557319223985893) (f64.mul (local.get $z) (f64.add (f64.const -0.000000025052108385441718) (f64.mul (local.get $z) (f64.add (f64.const 0.00000000016059043836821613) (f64.mul (local.get $z) (f64.const -0.0000000000007647163731819816)))))))))))))))))
  (func $rt.vha_cos_poly (param $r f64) (result f64)
    (local $z f64)
    (local.set $z (f64.mul (local.get $r) (local.get $r)))
    (f64.add (f64.const 1) (f64.mul (local.get $z) (f64.add (f64.const -0.5) (f64.mul (local.get $z) (f64.add (f64.const 0.041666666666666664) (f64.mul (local.get $z) (f64.add (f64.const -0.001388888888888889) (f64.mul (local.get $z) (f64.add (f64.const 0.0000248015873015873) (f64.mul (local.get $z) (f64.add (f64.const -0.00000027557319223985893) (f64.mul (local.get $z) (f64.add (f64.const 0.0000000020876756987868098) (f64.mul (local.get $z) (f64.const -0.000000000011470745597729725))))))))))))))))
  (func $rt.vha_trig (param $x f64) (param $k i32) (result f64)
    (local $n f64) (local $r f64) (local $q i32)
    (local.set $n (f64.nearest (f64.mul (local.get $x) (f64.const 0.6366197723675814))))
    (local.set $r (f64.sub (local.get $x) (f64.mul (local.get $n) (f64.const 1.5707963267341256))))
    (local.set $r (f64.sub (local.get $r) (f64.mul (local.get $n) (f64.const 0.0000000000607710050650619224932))))
    (local.set $r (f64.sub (local.get $r) (f64.mul (local.get $n) (f64.const 0.00000000000000000000202226624879595063154))))
    (local.set $q (i32.and (i32.add (i32.trunc_f64_s (local.get $n)) (local.get $k)) (i32.const 3)))
    (if (result f64) (i32.eq (local.get $q) (i32.const 0))
      (then (call $rt.vha_sin_poly (local.get $r)))
      (else (if (result f64) (i32.eq (local.get $q) (i32.const 1))
        (then (call $rt.vha_cos_poly (local.get $r)))
        (else (if (result f64) (i32.eq (local.get $q) (i32.const 2))
          (then (f64.neg (call $rt.vha_sin_poly (local.get $r))))
          (else (f64.neg (call $rt.vha_cos_poly (local.get $r))))))))))
  (func $rt.vha_sin (param $x f64) (result f64)
    (call $rt.vha_trig (local.get $x) (i32.const 0)))
  (func $rt.vha_cos (param $x f64) (result f64)
    (call $rt.vha_trig (local.get $x) (i32.const 1)))
  (func $rt.vha_tan (param $x f64) (result f64)
    (f64.div (call $rt.vha_sin (local.get $x)) (call $rt.vha_cos (local.get $x))))
)WAT";
    return text;
}

}  // namespace azora
