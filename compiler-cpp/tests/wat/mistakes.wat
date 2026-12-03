(module
  (func (i32.frobnicate)))
;;;;
(module (func (br $nowhere)))
;;;;
(module (func (drop (i32.const 4294967296))))
;;;;
(module (func (drop (i32.const -2147483649))))
;;;;

;;;;
(
;;;;
(module
;;;;
module
;;;;
(nodule)
;;;;
(module))
;;;;
(module) (module)
;;;;
(module (; open
;;;;
(module (data (i32.const 0) "open
;;;;
(module (func ; ))
;;;;
(module 5)
;;;;
(module (frob))
;;;;
(module ())
;;;;
(module ((func)))
;;;;
(module (func (local $a i32) (local $a i32)))
;;;;
(module (func (local $a)))
;;;;
(module (func (local i31)))
;;;;
(module (func (param (i32))))
;;;;
(module (func $f) (func $f))
;;;;
(module (func) (import "a" "b" (func)))
;;;;
(module (import "a" "b" (global i32)))
;;;;
(module (import "a" b (func)))
;;;;
(module (import a "b" (func)))
;;;;
(module (import "a" "b"))
;;;;
(module (func (import "a" "b")))
;;;;
(module (memory 1) (memory 1))
;;;;
(module (memory))
;;;;
(module (memory -1))
;;;;
(module (memory (data "a")))
;;;;
(module (table 1 externref))
;;;;
(module (table 1 funcref) (table 1 funcref))
;;;;
(module (table funcref))
;;;;
(module (export "x" (func $f)))
;;;;
(module (export "x" (memory $q)))
;;;;
(module (export "x" (tag 0)))
;;;;
(module (export x (func 0)))
;;;;
(module (export "x"))
;;;;
(module (export "x" (func)))
;;;;
(module (export "x" (global $g)))
;;;;
(module (start))
;;;;
(module (start $f))
;;;;
(module (start 3))
;;;;
(module (elem func $f))
;;;;
(module (elem (i32.const 0) (nop)))
;;;;
(module (elem (i32.const 0) $f))
;;;;
(module (data "a"))
;;;;
(module (data (i32.const 0) a))
;;;;
(module (data (offset (i32.const 0)) "a"))
;;;;
(module (global i32))
;;;;
(module (global))
;;;;
(module (global (mut) (i32.const 0)))
;;;;
(module (global i32 (global.get $x)))
;;;;
(module (type (struct)))
;;;;
(module (type))
;;;;
(module (type $a (func) (func)))
;;;;
(module (type $t (func (param i32))) (func (type $t) (param i64)))
;;;;
(module (func (type $x)))
;;;;
(module (func (type)))
;;;;
(module (func (type (func))))
;;;;
(module (func (param $a)))
;;;;
(module (func (i32.const)))
;;;;
(module (func (i32.const x)))
;;;;
(module (func (i32.const 1 2)))
;;;;
(module (func (f64.const x)))
;;;;
(module (func (f64.const 1e)))
;;;;
(module (func (f64.const 0x1pz)))
;;;;
(module (func (f64.const 0xg)))
;;;;
(module (func (f64.const nan:0xzz)))
;;;;
(module (func (f32.const 1.2.3)))
;;;;
(module (func (f64.const "a")))
;;;;
(module (func (local.get 1)))
;;;;
(module (func (local.get $a)))
;;;;
(module (func (local.get)))
;;;;
(module (func (call $f)))
;;;;
(module (func (call -1)))
;;;;
(module (func (call)))
;;;;
(module (func "text"))
;;;;
(module (func ("text")))
;;;;
(module (func (i32.load align=3 (i32.const 0))))
;;;;
(module (func (i32.load align=0 (i32.const 0))))
;;;;
(module (func (i32.load offset=x (i32.const 0))))
;;;;
(module (func (i32.load offset=-1 (i32.const 0))))
;;;;
(module (func (i8x16.replace_lane 16)))
;;;;
(module (func (v128.const i9x9 1)))
;;;;
(module (func (v128.const i32x4 1 2 3)))
;;;;
(module (func (v128.const i8x16 256)))
;;;;
(module (func (br_table)))
;;;;
(module (func (br_table (i32.const 0))))
;;;;
(module (func (memory.init $d)))
;;;;
(module (func (call_indirect $t (type 0))))
;;;;
(module (func (call_indirect (type))))
;;;;
(module (func (select (result i31))))
;;;;
(module (func (block (result x))))
;;;;
(module (func (block (type))))
;;;;
(module (data (i32.const 0) "\q"))
;;;;
(module (data (i32.const 0) "\u12"))
;;;;
(module (data (i32.const 0) "\u{12"))
;;;;
(module (data (i32.const 0) "\u{xyz}"))
;;;;
(module (data (i32.const 0) "\a"))
;;;;
(module (data (i32.const 0) "\
;;;;
(module

 (func
 "a
b"
 (frob)))
;;;;
(module (func (br 0) (br 5)))
;;;;
(module (func block nop))
;;;;
(module (func (block $a (block $a (br $a)))))
;;;;
(module (func end))
;;;;
(module (func (then)))
