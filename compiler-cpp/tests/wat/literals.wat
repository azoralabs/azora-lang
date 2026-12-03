(module (func (drop (i32.const 4294967295)) (drop (i64.const -129)) (drop (i32.const 0x7f)) (drop (i32.const -0x80000000)) (drop (i32.const +7)) (drop (i64.const 18446744073709551615)) (drop (i64.const -9223372036854775808)) (drop (i32.const 1_000_000)) (drop (i32.const 64)) (drop (i32.const -64)) (drop (i32.const -65)) (drop (i64.const 0xFFFF_FFFF_FFFF_FFFF))))
;;;;
(module (func (drop (f64.const 1.5)) (drop (f64.const -0x1.8p1)) (drop (f64.const inf)) (drop (f64.const -inf)) (drop (f64.const nan)) (drop (f64.const -nan)) (drop (f64.const nan:0x4000000000001)) (drop (f64.const -nan:0x8000000000000)) (drop (f64.const 1.0E-5)) (drop (f64.const 4.9E-324)) (drop (f64.const 1.7976931348623157E308)) (drop (f64.const 1e400)) (drop (f64.const 1e-400)) (drop (f64.const 0.1)) (drop (f64.const -0.0)) (drop (f64.const 5.)) (drop (f64.const .5)) (drop (f64.const 1_0.5)) (drop (f64.const NaN)) (drop (f64.const -Infinity)) (drop (f64.const 1.5d)) (drop (f64.const 0x1p64)) (drop (f64.const 0xA.8)) (drop (f64.const 0x1p-1074)) (drop (f64.const 0x1P+3)) (drop (f64.const 12345678901234567890123)) (drop (f64.const 00000000000000000000000000000000000000000000000000001e1)) (drop (f64.const 0.000000000000000000000000000000000000000000000000001e380)) (drop (f64.const 100000000000000000000000000000000000000000000000e-400))))
;;;;
(module (func (drop (f32.const 3.0)) (drop (f32.const 0.1)) (drop (f32.const 1e-45)) (drop (f32.const 1e39)) (drop (f32.const 1e-50)) (drop (f32.const -1e-50)) (drop (f32.const inf)) (drop (f32.const nan)) (drop (f32.const -nan)) (drop (f32.const nan:0x400000)) (drop (f32.const -nan:0x600000)) (drop (f32.const 0x1.8p1)) (drop (f32.const 16777217)) (drop (f32.const 1.00000017881393432617187499)) (drop (f32.const -0.0)) (drop (f32.const 1.5f))))
;;;;
(module (func (drop (v128.const i8x16 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 -1)) (drop (v128.const i16x8 0 1 2 3 4 5 6 65535)) (drop (v128.const i32x4 1 2 3 -4)) (drop (v128.const i64x2 0 -1)) (drop (v128.const f32x4 1 2 0.1 nan)) (drop (v128.const f64x2 0.1 inf))))
;;;;
(module (memory 1) (data (i32.const 8) "\06\00a\n\t\r\\\'\"\u{e9}\u{1F600}\u{d8_00}é漢😀\C3\a9 
 end"))
;;;;
(;(; nested ;) block ;) (module ;; a line
 (func $ünï (export "é😀") (nop)))  ;; after
;;;;
(module)
;;;;
(module (func (type 0)) (type (func)))
