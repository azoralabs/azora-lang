(module
  (func $answer (result i32) (i32.const 42))
  (export "answer" (func $answer)))
;;;;
(module (func $add (param $a i32) (param $b i32) (result i32) (local $t i64) (local i32 i32 f64) (i32.add (local.get $a) (local.get $b))))
;;;;
(module (func (param i32 i32) (result i32) local.get 0 local.get 1 i32.add))
;;;;
(module (func $f (block $outer (loop $inner (br_if $outer (i32.const 1)) (br $inner)))))
;;;;
(module (func (param $x i32) (result i32)
  block $a (result i32)
    loop $b
      local.get $x
      br_if $b
    end $b
    local.get $x
    if $c (result i32)
      i32.const 1
    else
      i32.const 2
    end
  end $a))
;;;;
(module (func (param $x i32) (result i32)
  (block $d (block $c (block $b (block $a (br_table $a $b $c $d (local.get $x))) (return (i32.const 1))) (return (i32.const 2))) (return (i32.const 3))) (i32.const 4)))
;;;;
(module (func (param i32) block block local.get 0 br_table 0 1 0 end end))
;;;;
(module (func (result i64) (select (i64.const 1) (i64.const 2) (i32.const 0))) (func (result i32) (select (result i32) (i32.const 1) (i32.const 2) (i32.const 0))) (func (drop (select (result f32 ) (f32.const 1) (f32.const 2) (i32.const 0)))))
;;;;
(module (type $t (func (param i32) (result i32))) (type (func)) (type $same (func (param i32) (result i32)))
  (table $tab 3 10 funcref) (elem (i32.const 0) $f $f $g) (elem $seg (table $tab) (i32.const 1) func $g)
  (func $f (type $t) (param i32) (result i32) (call_indirect (type $t) (local.get 0) (i32.const 0)))
  (func $g (type $same) (local.get 0))
  (func (drop (call_indirect $tab (param i32) (result i32) (i32.const 1) (i32.const 2))))
  (func (call_indirect (i32.const 2))) (func (param i32) (result i32) local.get 0 i32.const 1 call_indirect (type $t)))
;;;;
(module (func (param i32 i32) (result i32 i32) (block (param i32) (result i32 i32) (i32.const 1) (i32.const 2))) (func (result i32) (if (result i32) (i32.const 1) (then (i32.const 2)) (else (i32.const 3)))) (func (if $l (i32.const 1) (then (br $l) (nop)))) (func (if (i32.const 1) (then) (else (unreachable)))))
;;;;
(module (import "env" "print_i32" (func $print (param i32))) (import "host" "\u{e9}\ff" (func (result f64))) (memory $m (export "mem") 1 16) (start $main) (func $main (export "main") (export "again") (call $print (i32.const 7)) (call 0 (i32.const 1)) (drop (call 1))))
;;;;
(module (global $g (mut i32) (i32.const 5)) (global (export "c") i64 (i64.const -1)) (global $h (export "h") (mut f64) (f64.const 0.5))
  (export "g" (global $g)) (export "g1" (global 1)) (func (global.set $g (global.get $g)) (global.set 2 (f64.const 1))))
;;;;
(module (memory $m 1) (data $d (i32.const 8) "a" "\00\ff" "b") (data (memory $m) (i32.const 64) "z")
  (func (memory.init $d (i32.const 0) (i32.const 0) (i32.const 1)) (data.drop $d) (data.drop 1)
    (memory.copy (i32.const 0) (i32.const 16) (i32.const 4)) (memory.fill (i32.const 0) (i32.const 1) (i32.const 4))
    (drop (memory.size)) (drop (memory.grow (i32.const 1))) (drop (memory.grow $m (i32.const 1))) (drop (memory.size 0))))
;;;;
(module (memory 1) (func (i32.store offset=4 (i32.const 0) (i32.const 7)) (drop (i64.load (i32.const 8)))
  (drop (i64.load32_u offset=0x10 align=2 (i32.const 8))) (i32.store8 (i32.const 1) (i32.const 2)) (f64.store align=1 offset=1_000 (i32.const 0) (f64.const 0))
  i32.const 0 i32.load offset=300 align=4 drop))
;;;;
(module (func (drop (i32.trunc_sat_f64_u (f64.const 1))) (drop (i64.trunc_sat_f32_s (f32.const 1))) (drop (i64.extend32_s (i64.const 1))) (drop (i32.rotr (i32.const 1) (i32.const 2))) (drop (f32.copysign (f32.const 1) (f32.const -1)))))
