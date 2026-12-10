(module
  (import "env" "print_i32" (func $print_i32 (param i32)))
  (import "env" "print_i64" (func $print_i64 (param i64)))
  (import "env" "print_f64" (func $print_f64 (param f64)))
  (import "env" "print_f32" (func $print_f32 (param f32)))
  (import "env" "print_bool" (func $print_bool (param i32)))
  (import "env" "print_str" (func $print_str (param i32)))
  (import "env" "write_i32" (func $write_i32 (param i32)))
  (import "env" "write_i64" (func $write_i64 (param i64)))
  (import "env" "write_f64" (func $write_f64 (param f64)))
  (import "env" "write_f32" (func $write_f32 (param f32)))
  (import "env" "write_bool" (func $write_bool (param i32)))
  (import "env" "write_str" (func $write_str (param i32)))
  (func $exp (param $a0 f64) (result f64)
    (call $rm.exp (local.get $a0))
  )
  (func $log (param $a0 f64) (result f64)
    (call $rm.log (local.get $a0))
  )
  (func $log2 (param $a0 f64) (result f64)
    (call $rm.log2 (local.get $a0))
  )
  (func $log10 (param $a0 f64) (result f64)
    (call $rm.log10 (local.get $a0))
  )
  (func $exp2 (param $a0 f64) (result f64)
    (call $rm.exp2 (local.get $a0))
  )
  (func $cbrt (param $a0 f64) (result f64)
    (call $rm.cbrt (local.get $a0))
  )
  (memory (export "memory") 16)
  (global $__free_lists i32 (i32.const 6192))
  (global $__heap (mut i32) (i32.const 6320))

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
    (if (i32.gt_u (local.get $size) (i32.const 1073741824)) (then unreachable))
    (local.set $class (i32.const 3))
    (if (i32.gt_u (local.get $size) (i32.const 8))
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
    (i32.store offset=4 (local.get $block) (i32.const 1098542913))
    (i32.add (local.get $block) (i32.const 8)))
  (func $__free (param $p i32)
    (local $block i32) (local $class i32) (local $head i32)
    (if (i32.eqz (local.get $p)) (then (return)))
    (if (i32.or
          (i32.or
            (i32.lt_u (local.get $p) (i32.add (global.get $__free_lists) (i32.const 136)))
            (i32.ge_u (local.get $p) (global.get $__heap)))
          (i32.and (local.get $p) (i32.const 7)))
      (then unreachable))
    (local.set $block (i32.sub (local.get $p) (i32.const 8)))
    (if (i32.ne (i32.load offset=4 (local.get $block)) (i32.const 1098542913)) (then unreachable))
    (local.set $class (i32.load (local.get $block)))
    (if (i32.or (i32.lt_u (local.get $class) (i32.const 3)) (i32.gt_u (local.get $class) (i32.const 30)))
      (then unreachable))
    (i32.store offset=4 (local.get $block) (i32.const 1098542918))
    (local.set $head (i32.add (global.get $__free_lists) (i32.shl (local.get $class) (i32.const 2))))
    (i32.store (local.get $p) (i32.load (local.get $head)))
    (i32.store (local.get $head) (local.get $block)))
  (func $__alloc_buffer (param $count i32) (param $stride i32) (result i32)
    (if (i32.gt_u (local.get $count) (i32.div_u (i32.const 1073741824) (local.get $stride)))
      (then unreachable))
    (call $__alloc (i32.mul (local.get $count) (local.get $stride))))

  (func $__str_concat (param $a i32) (param $b i32) (result i32)
    (local $la i32) (local $lb i32) (local $p i32)
    (local.set $la (i32.load (local.get $a)))
    (local.set $lb (i32.load (local.get $b)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (i32.add (local.get $la) (local.get $lb)))))
    (i32.store (local.get $p) (i32.add (local.get $la) (local.get $lb)))
    (memory.copy (i32.add (local.get $p) (i32.const 4)) (i32.add (local.get $a) (i32.const 4)) (local.get $la))
    (memory.copy (i32.add (local.get $p) (i32.add (i32.const 4) (local.get $la))) (i32.add (local.get $b) (i32.const 4)) (local.get $lb))
    (local.get $p))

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
  (func $rm.twoSum (param $a f64) (param $b f64) (result f64 f64)
    (local $s f64)
    (local $bb f64)
    local.get $a
    local.get $b
    f64.add
    local.set $s
    local.get $s
    local.get $a
    f64.sub
    local.set $bb
    local.get $s
    local.get $a
    local.get $s
    local.get $bb
    f64.sub
    f64.sub
    local.get $b
    local.get $bb
    f64.sub
    f64.add
    return
    unreachable
  )
  (func $rm.fastTwoSum (param $a f64) (param $b f64) (result f64 f64)
    (local $s f64)
    local.get $a
    local.get $b
    f64.add
    local.set $s
    local.get $s
    local.get $b
    local.get $s
    local.get $a
    f64.sub
    f64.sub
    return
    unreachable
  )
  (func $rm.split (param $a f64) (result f64 f64)
    (local $t f64)
    (local $h f64)
    f64.const 134217729
    local.get $a
    f64.mul
    local.set $t
    local.get $t
    local.get $t
    local.get $a
    f64.sub
    f64.sub
    local.set $h
    local.get $h
    local.get $a
    local.get $h
    f64.sub
    return
    unreachable
  )
  (func $rm.twoProd (param $a f64) (param $b f64) (result f64 f64)
    (local $p f64)
    (local $ah f64)
    (local $al f64)
    (local $bh f64)
    (local $bl f64)
    local.get $a
    local.get $b
    f64.mul
    local.set $p
    local.get $a
    call $rm.split
    local.set $al
    local.set $ah
    local.get $b
    call $rm.split
    local.set $bl
    local.set $bh
    local.get $p
    local.get $ah
    local.get $bh
    f64.mul
    local.get $p
    f64.sub
    local.get $ah
    local.get $bl
    f64.mul
    f64.add
    local.get $al
    local.get $bh
    f64.mul
    f64.add
    local.get $al
    local.get $bl
    f64.mul
    f64.add
    return
    unreachable
  )
  (func $rm.ddMul (param $ah f64) (param $al f64) (param $bh f64) (param $bl f64) (result f64 f64)
    (local $ph f64)
    (local $pl f64)
    local.get $ah
    local.get $bh
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $ph
    local.get $pl
    local.get $ah
    local.get $bl
    f64.mul
    local.get $al
    local.get $bh
    f64.mul
    f64.add
    f64.add
    call $rm.fastTwoSum
    return
    unreachable
  )
  (func $rm.ddMulD (param $ah f64) (param $al f64) (param $b f64) (result f64 f64)
    (local $ph f64)
    (local $pl f64)
    local.get $ah
    local.get $b
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $ph
    local.get $pl
    local.get $al
    local.get $b
    f64.mul
    f64.add
    call $rm.fastTwoSum
    return
    unreachable
  )
  (func $rm.ddAdd (param $ah f64) (param $al f64) (param $bh f64) (param $bl f64) (result f64 f64)
    (local $sh f64)
    (local $sl f64)
    local.get $ah
    local.get $bh
    call $rm.twoSum
    local.set $sl
    local.set $sh
    local.get $sh
    local.get $sl
    local.get $al
    local.get $bl
    f64.add
    f64.add
    call $rm.fastTwoSum
    return
    unreachable
  )
  (func $rm.nearest (param $x f64) (result f64)
    (local $c f64)
    local.get $x
    f64.abs
    f64.const 4503599627370496
    f64.ge
    if
    local.get $x
    return
    end
    f64.const -4503599627370496
    f64.const 4503599627370496
    local.get $x
    f64.const 0
    f64.lt
    select
    local.set $c
    local.get $x
    local.get $c
    f64.add
    local.get $c
    f64.sub
    return
    unreachable
  )
  (func $rm.decided (param $hi f64) (param $lo f64) (param $err f64) (result i32 f64)
    (local $a f64)
    local.get $hi
    local.get $lo
    local.get $err
    f64.add
    f64.add
    local.set $a
    local.get $a
    local.get $hi
    local.get $lo
    local.get $err
    f64.sub
    f64.add
    f64.eq
    local.get $a
    return
    unreachable
  )
  (func $rm.scaleRound (param $vh f64) (param $vl f64) (param $k i64) (param $below i32) (result f64)
    (local $s f64)
    (local $h f64)
    (local $l f64)
    (local $n f64)
    (local $d f64)
    local.get $k
    i64.const 1023
    i64.gt_s
    if
    local.get $vh
    local.get $k
    i64.const 1023
    i64.sub
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    f64.const 8.98846567431158e+307
    f64.mul
    return
    end
    local.get $k
    i64.const -1021
    i64.ge_s
    if
    local.get $vh
    local.get $k
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    return
    end
    local.get $k
    i64.const 1074
    i64.add
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    local.set $s
    local.get $vh
    local.get $s
    f64.mul
    local.set $h
    local.get $vl
    local.get $s
    f64.mul
    local.set $l
    local.get $h
    call $rm.nearest
    local.set $n
    local.get $h
    local.get $n
    f64.sub
    local.get $l
    f64.add
    local.set $d
    local.get $d
    f64.const 0.5
    f64.gt
    if
    local.get $n
    f64.const 1
    f64.add
    local.set $n
    else
    local.get $d
    f64.const -0.5
    f64.lt
    local.get $below
    local.get $d
    f64.const -0.5
    f64.eq
    i32.and
    i32.or
    if
    local.get $n
    f64.const 1
    f64.sub
    local.set $n
    end
    end
    local.get $n
    f64.const 5e-324
    f64.mul
    return
    unreachable
  )
  (func $rm.expFast (param $th f64) (param $tl f64) (result i64 f64 f64)
    (local $nd f64)
    (local $n i64)
    (local $j i64)
    (local $sh f64)
    (local $sl f64)
    (local $rh f64)
    (local $rl f64)
    (local $p f64)
    (local $eh f64)
    (local $el f64)
    (local $h f64)
    (local $l f64)
    (local $ph f64)
    (local $pl f64)
    (local $uh f64)
    (local $ul f64)
    local.get $th
    f64.const 184.6649652337873
    f64.mul
    call $rm.nearest
    local.set $nd
    local.get $nd
    i64.trunc_f64_s
    local.set $n
    local.get $n
    i64.const 127
    i64.and
    local.set $j
    local.get $th
    local.get $nd
    f64.const 0.005415212347998022
    f64.mul
    f64.sub
    local.get $nd
    f64.const 1.2655086083012853e-13
    f64.mul
    f64.neg
    call $rm.twoSum
    local.set $sl
    local.set $sh
    local.get $sh
    local.get $sl
    local.get $tl
    local.get $nd
    f64.const 3.1258479278239995e-24
    f64.mul
    f64.sub
    f64.add
    call $rm.fastTwoSum
    local.set $rl
    local.set $rh
    local.get $rh
    local.get $rh
    f64.mul
    f64.const 0.5
    local.get $rh
    f64.const 0.16666666666666666
    local.get $rh
    f64.const 0.041666666666666664
    local.get $rh
    f64.const 0.008333333333333333
    local.get $rh
    f64.const 0.001388888888888889
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    local.set $p
    local.get $rh
    local.get $rl
    local.get $p
    f64.add
    call $rm.twoSum
    local.set $el
    local.set $eh
    i64.const 2
    local.get $j
    i64.mul
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=1072
    local.set $h
    i64.const 2
    local.get $j
    i64.mul
    i64.const 1
    i64.add
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=1072
    local.set $l
    local.get $h
    local.get $eh
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $h
    local.get $ph
    call $rm.twoSum
    local.set $ul
    local.set $uh
    local.get $n
    local.get $j
    i64.sub
    i64.const 128
    i64.div_s
    local.get $uh
    local.get $ul
    local.get $pl
    f64.add
    local.get $h
    local.get $el
    f64.mul
    f64.add
    local.get $l
    f64.add
    local.get $l
    local.get $eh
    f64.mul
    f64.add
    return
    unreachable
  )
  (func $rm.expKernel (param $rh f64) (param $rl f64) (result f64 f64)
    (local $t f64)
    (local $ah f64)
    (local $al f64)
    f64.const 8.896791392450574e-22
    local.get $rh
    f64.mul
    f64.const 1.9572941063391263e-20
    f64.add
    local.get $rh
    f64.mul
    f64.const 4.110317623312165e-19
    f64.add
    local.get $rh
    f64.mul
    f64.const 8.22063524662433e-18
    f64.add
    local.get $rh
    f64.mul
    f64.const 1.5619206968586225e-16
    f64.add
    local.get $rh
    f64.mul
    f64.const 2.8114572543455206e-15
    f64.add
    local.get $rh
    f64.mul
    f64.const 4.779477332387385e-14
    f64.add
    local.get $rh
    f64.mul
    f64.const 7.647163731819816e-13
    f64.add
    local.get $rh
    f64.mul
    f64.const 1.1470745597729725e-11
    f64.add
    local.set $t
    local.get $t
    f64.const 0
    local.get $rh
    call $rm.ddMulD
    f64.const 1.6059043836821613e-10
    f64.const 1.2585294588752098e-26
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 2.08767569878681e-09
    f64.const -1.20734505911326e-25
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 2.505210838544172e-08
    f64.const -1.448814070935912e-24
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 2.755731922398589e-07
    f64.const 2.3767714622250297e-23
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 2.7557319223985893e-06
    f64.const -1.858393274046472e-22
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 2.48015873015873e-05
    f64.const 2.1511947866775882e-23
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.0001984126984126984
    f64.const 1.7209558293420705e-22
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.001388888888888889
    f64.const -5.300543954373577e-20
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.008333333333333333
    f64.const 1.1564823173178714e-19
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.041666666666666664
    f64.const 2.3129646346357427e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.16666666666666666
    f64.const 9.25185853854297e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 0.5
    f64.const 0
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 1
    f64.const 0
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $rh
    call $rm.ddMulD
    f64.const 1
    f64.const 0
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $ah
    local.get $rl
    f64.mul
    f64.add
    call $rm.fastTwoSum
    return
    unreachable
  )
  (func $rm.expExact (param $th f64) (param $tl f64) (result f64)
    (local $k f64)
    (local $sh f64)
    (local $sl f64)
    (local $rh f64)
    (local $rl f64)
    local.get $th
    f64.const 1.4426950408889634
    f64.mul
    call $rm.nearest
    local.set $k
    local.get $th
    local.get $k
    f64.const 0.6931471805598903
    f64.mul
    f64.sub
    local.get $k
    f64.const 5.49792301870721e-14
    f64.mul
    f64.neg
    call $rm.twoSum
    local.set $sl
    local.set $sh
    local.get $sh
    local.get $sl
    local.get $tl
    local.get $k
    f64.const 1.1612227229362532e-26
    f64.mul
    f64.sub
    f64.add
    call $rm.fastTwoSum
    local.set $rl
    local.set $rh
    local.get $rh
    local.get $rl
    call $rm.expKernel
    local.get $k
    i64.trunc_f64_s
    i32.const 0
    call $rm.scaleRound
    return
    unreachable
  )
  (func $rm.exp (param $x f64) (result f64)
    (local $m i64)
    (local $hi f64)
    (local $lo f64)
    (local $ok i32)
    (local $out f64)
    local.get $x
    local.get $x
    f64.ne
    if
    local.get $x
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const 709.8
    f64.gt
    if
    f64.const inf
    return
    end
    local.get $x
    f64.const -746
    f64.lt
    if
    f64.const 0
    return
    end
    local.get $x
    f64.abs
    f64.const 5.551115123125783e-17
    f64.lt
    if
    f64.const 1
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const -708
    f64.ge
    if
    local.get $x
    f64.const 0
    call $rm.expFast
    local.set $lo
    local.set $hi
    local.set $m
    local.get $hi
    local.get $lo
    local.get $hi
    f64.const 1.0842021724855044e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $m
    i64.const 1023
    i64.gt_s
    if
    local.get $out
    f64.const 2
    f64.mul
    local.get $m
    i64.const 1
    i64.sub
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    return
    end
    local.get $out
    local.get $m
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    return
    end
    end
    local.get $x
    f64.const 0
    call $rm.expExact
    return
    unreachable
  )
  (func $rm.logFast (param $x f64) (param $bias i64) (result f64 f64)
    (local $b i64)
    (local $e i64)
    (local $i i64)
    (local $m f64)
    (local $ph f64)
    (local $pl f64)
    (local $rh f64)
    (local $rl f64)
    (local $qh f64)
    (local $ql f64)
    (local $p f64)
    (local $ed f64)
    (local $s1h f64)
    (local $s1l f64)
    (local $s2h f64)
    (local $s2l f64)
    (local $s3h f64)
    (local $s3l f64)
    local.get $x
    i64.reinterpret_f64
    local.set $b
    local.get $b
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    i64.const 1023
    i64.sub
    local.get $bias
    i64.add
    local.set $e
    local.get $b
    i64.const 45
    i64.shr_u
    i64.const 127
    i64.and
    local.set $i
    local.get $b
    i64.const 4503599627370495
    i64.and
    i64.const 4607182418800017408
    i64.or
    f64.reinterpret_i64
    local.set $m
    local.get $i
    i64.const 64
    i64.ge_s
    if
    local.get $m
    f64.const 0.5
    f64.mul
    local.set $m
    local.get $e
    i64.const 1
    i64.add
    local.set $e
    end
    local.get $m
    i64.const 3
    local.get $i
    i64.mul
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=3120
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $ph
    f64.const 1
    f64.sub
    local.get $pl
    call $rm.fastTwoSum
    local.set $rl
    local.set $rh
    local.get $rh
    local.get $rh
    call $rm.twoProd
    local.set $ql
    local.set $qh
    local.get $rh
    local.get $qh
    f64.mul
    f64.const 0.3333333333333333
    local.get $rh
    f64.const -0.25
    local.get $rh
    f64.const 0.2
    local.get $rh
    f64.const -0.16666666666666666
    local.get $rh
    f64.const 0.14285714285714285
    local.get $rh
    f64.const -0.125
    local.get $rh
    f64.const 0.1111111111111111
    local.get $rh
    f64.const -0.1
    local.get $rh
    f64.const 0.09090909090909091
    local.get $rh
    f64.const -0.08333333333333333
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    local.set $p
    local.get $e
    f64.convert_i64_s
    local.set $ed
    local.get $ed
    f64.const 0.6931471805598903
    f64.mul
    i64.const 3
    local.get $i
    i64.mul
    i64.const 1
    i64.add
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=3120
    call $rm.twoSum
    local.set $s1l
    local.set $s1h
    local.get $s1h
    local.get $rh
    call $rm.twoSum
    local.set $s2l
    local.set $s2h
    local.get $s2h
    f64.const -0.5
    local.get $qh
    f64.mul
    call $rm.twoSum
    local.set $s3l
    local.set $s3h
    local.get $s3h
    local.get $s1l
    local.get $s2l
    f64.add
    local.get $s3l
    f64.add
    local.get $ed
    f64.const 5.49792301870721e-14
    f64.mul
    f64.add
    i64.const 3
    local.get $i
    i64.mul
    i64.const 2
    i64.add
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=3120
    f64.add
    local.get $rl
    f64.add
    local.get $rl
    local.get $rh
    f64.mul
    f64.sub
    f64.const 0.5
    local.get $ql
    f64.mul
    f64.sub
    local.get $p
    f64.add
    local.get $ed
    f64.const 1.1612227229362532e-26
    f64.mul
    f64.add
    return
    unreachable
  )
  (func $rm.logNormalExact (param $x f64) (result f64 f64)
    (local $b i64)
    (local $k i64)
    (local $m f64)
    (local $num f64)
    (local $dh f64)
    (local $dl f64)
    (local $q f64)
    (local $ph f64)
    (local $pl f64)
    (local $sh f64)
    (local $sl f64)
    (local $zh f64)
    (local $zl f64)
    (local $t f64)
    (local $ah f64)
    (local $al f64)
    (local $vh f64)
    (local $vl f64)
    (local $lh f64)
    (local $ll f64)
    (local $kd f64)
    (local $kh f64)
    (local $kl f64)
    local.get $x
    i64.reinterpret_f64
    local.set $b
    local.get $b
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    i64.const 1023
    i64.sub
    local.set $k
    local.get $b
    i64.const 4503599627370495
    i64.and
    i64.const 4607182418800017408
    i64.or
    f64.reinterpret_i64
    local.set $m
    local.get $m
    f64.const 1.4142135623730951
    f64.gt
    if
    local.get $m
    f64.const 0.5
    f64.mul
    local.set $m
    local.get $k
    i64.const 1
    i64.add
    local.set $k
    end
    local.get $m
    f64.const 1
    f64.sub
    local.set $num
    local.get $m
    f64.const 1
    call $rm.twoSum
    local.set $dl
    local.set $dh
    local.get $num
    local.get $dh
    f64.div
    local.set $q
    local.get $q
    local.get $dh
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $q
    local.get $num
    local.get $ph
    f64.sub
    local.get $pl
    f64.sub
    local.get $q
    local.get $dl
    f64.mul
    f64.sub
    local.get $dh
    f64.div
    call $rm.fastTwoSum
    local.set $sl
    local.set $sh
    local.get $sh
    local.get $sl
    local.get $sh
    local.get $sl
    call $rm.ddMul
    local.set $zl
    local.set $zh
    f64.const 0.024390243902439025
    local.get $zh
    f64.mul
    f64.const 0.02564102564102564
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.02702702702702703
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.02857142857142857
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.030303030303030304
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.03225806451612903
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.034482758620689655
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.037037037037037035
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.04
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.043478260869565216
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.047619047619047616
    f64.add
    local.set $t
    local.get $t
    f64.const 0
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.05263157894736842
    f64.const 2.921639538487254e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.058823529411764705
    f64.const 8.163404592832033e-19
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.06666666666666667
    f64.const 9.251858538542971e-19
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.07692307692307693
    f64.const -4.270088556250602e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.09090909090909091
    f64.const -2.523234146875356e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.1111111111111111
    f64.const 6.1679056923619804e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.14285714285714285
    f64.const 7.93016446160826e-18
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.2
    f64.const -1.1102230246251566e-17
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.3333333333333333
    f64.const 1.850371707708594e-17
    call $rm.ddAdd
    local.set $al
    local.set $ah
    local.get $ah
    local.get $al
    local.get $zh
    local.get $zl
    call $rm.ddMul
    local.get $sh
    local.get $sl
    call $rm.ddMul
    local.set $vl
    local.set $vh
    local.get $sh
    local.get $sl
    local.get $vh
    local.get $vl
    call $rm.ddAdd
    local.set $ll
    local.set $lh
    local.get $k
    f64.convert_i64_s
    local.set $kd
    local.get $kd
    f64.const 0.6931471805598903
    f64.mul
    local.get $kd
    f64.const 5.49792301870721e-14
    f64.mul
    call $rm.fastTwoSum
    local.set $kl
    local.set $kh
    local.get $kh
    local.get $kl
    local.get $kd
    f64.const 1.1612227229362532e-26
    f64.mul
    f64.add
    local.get $lh
    f64.const 2
    f64.mul
    local.get $ll
    f64.const 2
    f64.mul
    call $rm.ddAdd
    return
    unreachable
  )
  (func $rm.logExact (param $x f64) (result f64 f64)
    (local $rh f64)
    (local $rl f64)
    (local $kh f64)
    (local $kl f64)
    local.get $x
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $x
    f64.const 18014398509481984
    f64.mul
    call $rm.logNormalExact
    local.set $rl
    local.set $rh
    f64.const -54
    f64.const 0.6931471805598903
    f64.mul
    f64.const -54
    f64.const 5.49792301870721e-14
    f64.mul
    call $rm.fastTwoSum
    local.set $kl
    local.set $kh
    local.get $rh
    local.get $rl
    local.get $kh
    local.get $kl
    f64.const -54
    f64.const 1.1612227229362532e-26
    f64.mul
    f64.add
    call $rm.ddAdd
    return
    end
    local.get $x
    call $rm.logNormalExact
    return
    unreachable
  )
  (func $rm.log (param $x f64) (result f64)
    (local $s f64)
    (local $bias i64)
    (local $hi f64)
    (local $lo f64)
    (local $ok i32)
    (local $out f64)
    (local $h f64)
    (local $l f64)
    local.get $x
    local.get $x
    f64.ne
    if
    local.get $x
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const 0
    f64.lt
    if
    f64.const nan
    return
    end
    local.get $x
    f64.const 0
    f64.eq
    if
    f64.const -inf
    return
    end
    local.get $x
    f64.const inf
    f64.eq
    if
    local.get $x
    return
    end
    local.get $x
    local.set $s
    i64.const 0
    local.set $bias
    local.get $x
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $x
    f64.const 18014398509481984
    f64.mul
    local.set $s
    i64.const -54
    local.set $bias
    end
    local.get $s
    local.get $bias
    call $rm.logFast
    local.set $lo
    local.set $hi
    local.get $hi
    local.get $lo
    local.get $hi
    f64.abs
    f64.const 1.0842021724855044e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $out
    return
    end
    local.get $x
    call $rm.logExact
    local.set $l
    local.set $h
    local.get $h
    return
    unreachable
  )
  (func $rm.exp2 (param $x f64) (result f64)
    (local $th f64)
    (local $tl f64)
    (local $m i64)
    (local $hi f64)
    (local $lo f64)
    (local $ok i32)
    (local $out f64)
    (local $k f64)
    (local $rh f64)
    (local $rl f64)
    local.get $x
    local.get $x
    f64.ne
    if
    local.get $x
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const 1024
    f64.ge
    if
    f64.const inf
    return
    end
    local.get $x
    f64.const -1075
    f64.le
    if
    f64.const 0
    return
    end
    local.get $x
    f64.abs
    f64.const 5.551115123125783e-17
    f64.lt
    if
    f64.const 1
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const -1022
    f64.ge
    if
    local.get $x
    f64.const 0.6931471805599453
    call $rm.twoProd
    local.set $tl
    local.set $th
    local.get $th
    local.get $tl
    local.get $x
    f64.const 2.3190468138462996e-17
    f64.mul
    f64.add
    call $rm.fastTwoSum
    local.set $tl
    local.set $th
    local.get $th
    local.get $tl
    call $rm.expFast
    local.set $lo
    local.set $hi
    local.set $m
    local.get $hi
    local.get $lo
    local.get $hi
    f64.const 1.0842021724855044e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $m
    i64.const 1023
    i64.gt_s
    if
    local.get $out
    f64.const 2
    f64.mul
    local.get $m
    i64.const 1
    i64.sub
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    return
    end
    local.get $out
    local.get $m
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    return
    end
    end
    local.get $x
    call $rm.nearest
    local.set $k
    f64.const 0.6931471805599453
    f64.const 2.3190468138462996e-17
    local.get $x
    local.get $k
    f64.sub
    call $rm.ddMulD
    local.set $rl
    local.set $rh
    local.get $rh
    local.get $rl
    call $rm.expKernel
    local.get $k
    i64.trunc_f64_s
    i32.const 0
    call $rm.scaleRound
    return
    unreachable
  )
  (func $rm.logTimes (param $x f64) (param $ch f64) (param $cl f64) (result f64)
    (local $s f64)
    (local $bias i64)
    (local $hi f64)
    (local $lo f64)
    (local $h f64)
    (local $l f64)
    (local $ok i32)
    (local $out f64)
    (local $eh f64)
    (local $el f64)
    local.get $x
    local.get $x
    f64.ne
    if
    local.get $x
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.const 0
    f64.lt
    if
    f64.const nan
    return
    end
    local.get $x
    f64.const 0
    f64.eq
    if
    f64.const -inf
    return
    end
    local.get $x
    f64.const inf
    f64.eq
    if
    local.get $x
    return
    end
    local.get $x
    local.set $s
    i64.const 0
    local.set $bias
    local.get $x
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $x
    f64.const 18014398509481984
    f64.mul
    local.set $s
    i64.const -54
    local.set $bias
    end
    local.get $s
    local.get $bias
    call $rm.logFast
    local.set $lo
    local.set $hi
    local.get $hi
    local.get $lo
    call $rm.fastTwoSum
    local.set $lo
    local.set $hi
    local.get $hi
    local.get $lo
    local.get $ch
    local.get $cl
    call $rm.ddMul
    local.set $l
    local.set $h
    local.get $h
    local.get $l
    local.get $h
    f64.abs
    f64.const 1.0842021724855044e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $out
    return
    end
    local.get $x
    call $rm.logExact
    local.get $ch
    local.get $cl
    call $rm.ddMul
    local.set $el
    local.set $eh
    local.get $eh
    return
    unreachable
  )
  (func $rm.log2 (param $x f64) (result f64)
    local.get $x
    f64.const 1.4426950408889634
    f64.const 2.0355273740931033e-17
    call $rm.logTimes
    return
    unreachable
  )
  (func $rm.log10 (param $x f64) (result f64)
    local.get $x
    f64.const 0.4342944819032518
    f64.const 1.098319650216765e-17
    call $rm.logTimes
    return
    unreachable
  )
  (func $rm.cbrt (param $x f64) (result f64)
    (local $ax f64)
    (local $bias i64)
    (local $b i64)
    (local $e i64)
    (local $q i64)
    (local $r i64)
    (local $m f64)
    (local $f f64)
    (local $y f64)
    (local $p1 f64)
    (local $e1 f64)
    (local $p2 f64)
    (local $e2 f64)
    (local $c f64)
    (local $h f64)
    (local $l f64)
    (local $out f64)
    local.get $x
    local.get $x
    f64.sub
    f64.const 0
    f64.ne
    local.get $x
    f64.const 0
    f64.eq
    i32.or
    if
    local.get $x
    local.get $x
    f64.add
    return
    end
    local.get $x
    f64.abs
    local.set $ax
    i64.const 0
    local.set $bias
    local.get $ax
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $ax
    f64.const 18014398509481984
    f64.mul
    local.set $ax
    i64.const -18
    local.set $bias
    end
    local.get $ax
    i64.reinterpret_f64
    local.set $b
    local.get $b
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    i64.const 1023
    i64.sub
    local.set $e
    local.get $e
    i64.const 1200
    i64.add
    i64.const 3
    i64.div_s
    i64.const 400
    i64.sub
    local.set $q
    local.get $e
    i64.const 3
    local.get $q
    i64.mul
    i64.sub
    local.set $r
    local.get $b
    i64.const 4503599627370495
    i64.and
    local.get $r
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    i64.or
    f64.reinterpret_i64
    local.set $m
    local.get $b
    i64.const 4503599627370495
    i64.and
    i64.const 4607182418800017408
    i64.or
    f64.reinterpret_i64
    local.set $f
    f64.const 0.5092481335492542
    local.get $f
    f64.const 0.7117423866025611
    local.get $f
    f64.const -0.29395411808479627
    local.get $f
    f64.const 0.08307903547962527
    local.get $f
    f64.const -0.010102212336337315
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.const 1
    f64.const 1.2599210498948732
    f64.const 1.5874010519681996
    local.get $r
    i64.const 1
    i64.eq
    select
    local.get $r
    i64.const 0
    i64.eq
    select
    f64.mul
    local.set $y
    local.get $y
    local.get $m
    local.get $y
    local.get $y
    f64.mul
    f64.div
    local.get $y
    f64.sub
    f64.const 0.3333333333333333
    f64.mul
    f64.add
    local.set $y
    local.get $y
    local.get $m
    local.get $y
    local.get $y
    f64.mul
    f64.div
    local.get $y
    f64.sub
    f64.const 0.3333333333333333
    f64.mul
    f64.add
    local.set $y
    local.get $y
    local.get $y
    call $rm.twoProd
    local.set $e1
    local.set $p1
    local.get $p1
    local.get $y
    call $rm.twoProd
    local.set $e2
    local.set $p2
    local.get $p2
    local.get $m
    f64.sub
    local.get $e2
    f64.add
    local.get $e1
    local.get $y
    f64.mul
    f64.add
    f64.const 3
    local.get $p1
    f64.mul
    f64.div
    local.set $c
    local.get $y
    local.get $c
    f64.neg
    call $rm.fastTwoSum
    local.set $l
    local.set $h
    local.get $h
    local.get $q
    local.get $bias
    i64.add
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    local.set $out
    local.get $out
    f64.neg
    local.get $out
    local.get $x
    f64.const 0
    f64.lt
    select
    return
    unreachable
  )

  (global $__utf8_at (mut i32) (i32.const 0))
  (func $__utf8_cont (param $s i32) (param $len i32) (param $i i32) (result i32)
    (local $b i32)
    (if (i32.ge_u (local.get $i) (local.get $len)) (then (return (i32.const -1))))
    (local.set $b (i32.load8_u (i32.add (i32.add (local.get $s) (i32.const 4)) (local.get $i))))
    (if (result i32) (i32.eq (i32.and (local.get $b) (i32.const 192)) (i32.const 128))
      (then (i32.and (local.get $b) (i32.const 63)))
      (else (i32.const -1))))
  (func $__utf8_next (param $s i32) (param $pos i32) (result i32)
    (local $len i32) (local $b0 i32) (local $c1 i32) (local $c2 i32) (local $c3 i32) (local $cp i32)
    (local.set $len (i32.load (local.get $s)))
    (local.set $b0 (i32.load8_u (i32.add (i32.add (local.get $s) (i32.const 4)) (local.get $pos))))
    (if (i32.lt_u (local.get $b0) (i32.const 128)) (then
      (global.set $__utf8_at (i32.add (local.get $pos) (i32.const 1)))
      (return (local.get $b0))))
    (if (i32.and (i32.ge_u (local.get $b0) (i32.const 194)) (i32.le_u (local.get $b0) (i32.const 223))) (then
      (local.set $c1 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 1))))
      (if (i32.ge_s (local.get $c1) (i32.const 0)) (then
        (global.set $__utf8_at (i32.add (local.get $pos) (i32.const 2)))
        (return (i32.or (i32.shl (i32.and (local.get $b0) (i32.const 31)) (i32.const 6)) (local.get $c1)))))))
    (if (i32.and (i32.ge_u (local.get $b0) (i32.const 224)) (i32.le_u (local.get $b0) (i32.const 239))) (then
      (local.set $c1 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 1))))
      (if (i32.ge_s (local.get $c1) (i32.const 0)) (then
        (local.set $c2 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 2))))
        (if (i32.ge_s (local.get $c2) (i32.const 0)) (then
          (local.set $cp (i32.or (i32.or (i32.shl (i32.and (local.get $b0) (i32.const 15)) (i32.const 12))
                                         (i32.shl (local.get $c1) (i32.const 6))) (local.get $c2)))
          (if (i32.eqz (i32.or (i32.lt_u (local.get $cp) (i32.const 2048))
                               (i32.and (i32.ge_u (local.get $cp) (i32.const 55296)) (i32.le_u (local.get $cp) (i32.const 57343))))) (then
            (global.set $__utf8_at (i32.add (local.get $pos) (i32.const 3)))
            (return (local.get $cp))))))))))
    (if (i32.and (i32.ge_u (local.get $b0) (i32.const 240)) (i32.le_u (local.get $b0) (i32.const 244))) (then
      (local.set $c1 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 1))))
      (if (i32.ge_s (local.get $c1) (i32.const 0)) (then
        (local.set $c2 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 2))))
        (if (i32.ge_s (local.get $c2) (i32.const 0)) (then
          (local.set $c3 (call $__utf8_cont (local.get $s) (local.get $len) (i32.add (local.get $pos) (i32.const 3))))
          (if (i32.ge_s (local.get $c3) (i32.const 0)) (then
            (local.set $cp (i32.or (i32.or (i32.or (i32.shl (i32.and (local.get $b0) (i32.const 7)) (i32.const 18))
                                                   (i32.shl (local.get $c1) (i32.const 12)))
                                           (i32.shl (local.get $c2) (i32.const 6))) (local.get $c3)))
            (if (i32.eqz (i32.or (i32.lt_u (local.get $cp) (i32.const 65536)) (i32.gt_u (local.get $cp) (i32.const 1114111)))) (then
              (global.set $__utf8_at (i32.add (local.get $pos) (i32.const 4)))
              (return (local.get $cp))))))))))))
    (global.set $__utf8_at (i32.add (local.get $pos) (i32.const 1)))
    (i32.const 65533))
  (func $__str_length (param $s i32) (result i32)
    (local $len i32) (local $pos i32) (local $n i32)
    (local.set $len (i32.load (local.get $s)))
    (block $done (loop $next
      (br_if $done (i32.ge_u (local.get $pos) (local.get $len)))
      (drop (call $__utf8_next (local.get $s) (local.get $pos)))
      (local.set $pos (global.get $__utf8_at))
      (local.set $n (i32.add (local.get $n) (i32.const 1)))
      (br $next)))
    (local.get $n))
  (func $__utf8_offset (param $s i32) (param $index i32) (result i32)
    (local $len i32) (local $pos i32) (local $n i32)
    (local.set $len (i32.load (local.get $s)))
    (block $done (loop $next
      (br_if $done (i32.eq (local.get $n) (local.get $index)))
      (if (i32.ge_u (local.get $pos) (local.get $len)) (then (return (i32.const -1))))
      (drop (call $__utf8_next (local.get $s) (local.get $pos)))
      (local.set $pos (global.get $__utf8_at))
      (local.set $n (i32.add (local.get $n) (i32.const 1)))
      (br $next)))
    (local.get $pos))
  (func $__utf8_index (param $s i32) (param $bytes i32) (result i32)
    (local $pos i32) (local $n i32)
    (block $done (loop $next
      (br_if $done (i32.ge_u (local.get $pos) (local.get $bytes)))
      (drop (call $__utf8_next (local.get $s) (local.get $pos)))
      (local.set $pos (global.get $__utf8_at))
      (local.set $n (i32.add (local.get $n) (i32.const 1)))
      (br $next)))
    (local.get $n))
  (func $__char_at (param $s i32) (param $i i32) (result i32)
    (local $off i32)
    (local.set $off (call $__utf8_offset (local.get $s) (local.get $i)))
    (if (i32.or (i32.lt_s (local.get $off) (i32.const 0)) (i32.ge_u (local.get $off) (i32.load (local.get $s)))) (then unreachable))
    (call $__utf8_next (local.get $s) (local.get $off)))
  (func $__bytes_eq (param $a i32) (param $b i32) (param $n i32) (result i32)
    (local $i i32)
    (block $end (loop $next
      (br_if $end (i32.ge_u (local.get $i) (local.get $n)))
      (if (i32.ne (i32.load8_u (i32.add (local.get $a) (local.get $i))) (i32.load8_u (i32.add (local.get $b) (local.get $i))))
        (then (return (i32.const 0))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $next)))
    (i32.const 1))
  (func $__byte_find (param $s i32) (param $sub i32) (result i32)
    (local $ls i32) (local $lsub i32) (local $i i32)
    (local.set $ls (i32.load (local.get $s)))
    (local.set $lsub (i32.load (local.get $sub)))
    (block $none (loop $scan
      (br_if $none (i32.gt_s (local.get $i) (i32.sub (local.get $ls) (local.get $lsub))))
      (if (call $__bytes_eq (i32.add (i32.add (local.get $s) (i32.const 4)) (local.get $i)) (i32.add (local.get $sub) (i32.const 4)) (local.get $lsub))
        (then (return (local.get $i))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $scan)))
    (i32.const -1))
  (func $__utf8_scalar (param $cp i32) (result i32)
    (if (result i32) (i32.or (i32.or (i32.lt_s (local.get $cp) (i32.const 0)) (i32.gt_s (local.get $cp) (i32.const 1114111)))
                             (i32.and (i32.ge_s (local.get $cp) (i32.const 55296)) (i32.le_s (local.get $cp) (i32.const 57343))))
      (then (i32.const 65533)) (else (local.get $cp))))
  (func $__utf8_width (param $cp i32) (result i32)
    (local $v i32)
    (local.set $v (call $__utf8_scalar (local.get $cp)))
    (if (result i32) (i32.lt_u (local.get $v) (i32.const 128)) (then (i32.const 1))
      (else (if (result i32) (i32.lt_u (local.get $v) (i32.const 2048)) (then (i32.const 2))
        (else (if (result i32) (i32.lt_u (local.get $v) (i32.const 65536)) (then (i32.const 3)) (else (i32.const 4))))))))
  (func $__utf8_put (param $cp i32) (param $dst i32) (result i32)
    (local $v i32)
    (local.set $v (call $__utf8_scalar (local.get $cp)))
    (if (i32.lt_u (local.get $v) (i32.const 128)) (then
      (i32.store8 (local.get $dst) (local.get $v))
      (return (i32.const 1))))
    (if (i32.lt_u (local.get $v) (i32.const 2048)) (then
      (i32.store8 (local.get $dst) (i32.or (i32.shr_u (local.get $v) (i32.const 6)) (i32.const 192)))
      (i32.store8 offset=1 (local.get $dst) (i32.or (i32.and (local.get $v) (i32.const 63)) (i32.const 128)))
      (return (i32.const 2))))
    (if (i32.lt_u (local.get $v) (i32.const 65536)) (then
      (i32.store8 (local.get $dst) (i32.or (i32.shr_u (local.get $v) (i32.const 12)) (i32.const 224)))
      (i32.store8 offset=1 (local.get $dst) (i32.or (i32.and (i32.shr_u (local.get $v) (i32.const 6)) (i32.const 63)) (i32.const 128)))
      (i32.store8 offset=2 (local.get $dst) (i32.or (i32.and (local.get $v) (i32.const 63)) (i32.const 128)))
      (return (i32.const 3))))
    (i32.store8 (local.get $dst) (i32.or (i32.shr_u (local.get $v) (i32.const 18)) (i32.const 240)))
    (i32.store8 offset=1 (local.get $dst) (i32.or (i32.and (i32.shr_u (local.get $v) (i32.const 12)) (i32.const 63)) (i32.const 128)))
    (i32.store8 offset=2 (local.get $dst) (i32.or (i32.and (i32.shr_u (local.get $v) (i32.const 6)) (i32.const 63)) (i32.const 128)))
    (i32.store8 offset=3 (local.get $dst) (i32.or (i32.and (local.get $v) (i32.const 63)) (i32.const 128)))
    (i32.const 4))
  (func $__char_to_str (param $cp i32) (result i32)
    (local $p i32)
    (local.set $p (call $__alloc (i32.const 8)))
    (i32.store (local.get $p) (call $__utf8_put (local.get $cp) (i32.add (local.get $p) (i32.const 4))))
    (local.get $p))
  (func $chr (param $i i32) (result i32)
    (local.get $i))
  (func $toChars (param $s i32) (result i32) (local $n i32) (local $a i32) (local $pos i32) (local $i i32)
    (local.set $n (call $__str_length (local.get $s)))
    (local.set $a (call $__alloc (i32.add (i32.const 4) (i32.mul (local.get $n) (i32.const 4)))))
    (i32.store (local.get $a) (local.get $n))
    (block $done (loop $next
      (br_if $done (i32.ge_s (local.get $i) (local.get $n)))
      (i32.store (i32.add (i32.add (local.get $a) (i32.const 4)) (i32.mul (local.get $i) (i32.const 4)))
        (call $__utf8_next (local.get $s) (local.get $pos)))
      (local.set $pos (global.get $__utf8_at))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $next)))
    (local.get $a))
  (func $fromChars (param $c i32) (result i32) (local $n i32) (local $i i32) (local $bytes i32) (local $p i32) (local $at i32)
    (local.set $n (i32.load (local.get $c)))
    (block $measured (loop $measure
      (br_if $measured (i32.ge_s (local.get $i) (local.get $n)))
      (local.set $bytes (i32.add (local.get $bytes)
        (call $__utf8_width (i32.load (i32.add (i32.add (local.get $c) (i32.const 4)) (i32.mul (local.get $i) (i32.const 4)))))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $measure)))
    (local.set $p (call $__alloc (i32.add (i32.const 4) (local.get $bytes))))
    (i32.store (local.get $p) (local.get $bytes))
    (local.set $i (i32.const 0))
    (block $written (loop $write
      (br_if $written (i32.ge_s (local.get $i) (local.get $n)))
      (local.set $at (i32.add (local.get $at)
        (call $__utf8_put (i32.load (i32.add (i32.add (local.get $c) (i32.const 4)) (i32.mul (local.get $i) (i32.const 4))))
                          (i32.add (i32.add (local.get $p) (i32.const 4)) (local.get $at)))))
      (local.set $i (i32.add (local.get $i) (i32.const 1)))
      (br $write)))
    (local.get $p))
  (func $main
    (local $one f64)
    (local $e f64)
    (local $four f64)
    (local $thousand f64)
    (local $three f64)
    (local $twentyseven f64)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local.set $one (f64.const 1.0))
    (local.set $e (f64.const 2.718281828459045))
    (local.set $four (f64.const 4.0))
    (local.set $thousand (f64.const 1000.0))
    (local.set $three (f64.const 3.0))
    (local.set $twentyseven (f64.const 27.0))
    (drop (block (result i32) (block (call $print_str (local.tee $__t0 (call $_doubleText (call $exp (local.get $one))))) (call $__free (local.get $__t0))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t1 (call $_doubleText (call $log (local.get $e))))) (call $__free (local.get $__t1))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t2 (call $_doubleText (call $log2 (local.get $four))))) (call $__free (local.get $__t2))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t3 (call $_doubleText (call $log10 (local.get $thousand))))) (call $__free (local.get $__t3))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t4 (call $_doubleText (call $exp2 (local.get $three))))) (call $__free (local.get $__t4))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t5 (call $_doubleText (call $cbrt (local.get $twentyseven))))) (call $__free (local.get $__t5))) (i32.const 0)))
  )
  (func $_doubleText (param $value f64) (result i32)
    (local $bits i64)
    (local $negative i32)
    (local $biased i32)
    (local $fraction i64)
    (local $__t0 i32)
    (local.set $bits (i64.reinterpret_f64 (local.get $value)))
    (local.set $negative (i64.ne (i64.shr_u (local.get $bits) (i64.const 63)) (i64.const 0)))
    (local.set $biased (i32.wrap_i64 (i64.and (i64.shr_u (local.get $bits) (i64.const 52)) (i64.const 2047))))
    (local.set $fraction (i64.and (local.get $bits) (i64.sub (i64.shl (i64.const 1) (i64.const 52)) (i64.const 1))))
    (if (i32.eq (local.get $biased) (i32.const 2047))
      (then
        (return (call $_specialText (i64.ne (local.get $fraction) (i64.const 0)) (local.get $negative)))
      ))
    (if (if (result i32) (i32.eq (local.get $biased) (i32.const 0)) (then (i64.eq (local.get $fraction) (i64.const 0))) (else (i32.const 0)))
      (then
        (return (call $_decimalLayout (local.get $negative) (block (result i32)
  (local.set $__t0 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.const 1) (i32.const 4)))))
  (i32.store (local.get $__t0) (i32.const 1))
  (local.get $__t0)) (i32.const 1) (i32.const 0)))
      ))
    (if (i32.eq (local.get $biased) (i32.const 0))
      (then
        (return (call $_realText (local.get $negative) (local.get $fraction) (i32.const -1074) (i32.const 53) (i32.const -1074)))
      ))
    (return (call $_realText (local.get $negative) (i64.or (local.get $fraction) (i64.shl (i64.const 1) (i64.const 52))) (i32.sub (local.get $biased) (i32.const 1075)) (i32.const 53) (i32.const -1074)))
  )
  (func $_floatText (param $value f32) (result i32)
    (local $bits i64)
    (local $negative i32)
    (local $biased i32)
    (local $fraction i64)
    (local $__t0 i32)
    (local.set $bits (i64.extend_i32_u (i32.reinterpret_f32 (local.get $value))))
    (local.set $negative (i64.ne (i64.shr_u (local.get $bits) (i64.const 31)) (i64.const 0)))
    (local.set $biased (i32.wrap_i64 (i64.and (i64.shr_u (local.get $bits) (i64.const 23)) (i64.const 255))))
    (local.set $fraction (i64.and (local.get $bits) (i64.const 8388607)))
    (if (i32.eq (local.get $biased) (i32.const 255))
      (then
        (return (call $_specialText (i64.ne (local.get $fraction) (i64.const 0)) (local.get $negative)))
      ))
    (if (if (result i32) (i32.eq (local.get $biased) (i32.const 0)) (then (i64.eq (local.get $fraction) (i64.const 0))) (else (i32.const 0)))
      (then
        (return (call $_decimalLayout (local.get $negative) (block (result i32)
  (local.set $__t0 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.const 1) (i32.const 4)))))
  (i32.store (local.get $__t0) (i32.const 1))
  (local.get $__t0)) (i32.const 1) (i32.const 0)))
      ))
    (if (i32.eq (local.get $biased) (i32.const 0))
      (then
        (return (call $_realText (local.get $negative) (local.get $fraction) (i32.const -149) (i32.const 24) (i32.const -149)))
      ))
    (return (call $_realText (local.get $negative) (i64.or (local.get $fraction) (i64.const 8388608)) (i32.sub (local.get $biased) (i32.const 150)) (i32.const 24) (i32.const -149)))
  )
  (func $_specialText (param $nan i32) (param $negative i32) (result i32)
    (return (call $fromChars (call $toChars (if (result i32) (local.get $nan) (then (i32.const 1024)) (else (if (result i32) (local.get $negative) (then (i32.const 1032)) (else (i32.const 1048))))))))
  )
  (func $_decimalLayout (param $negative i32) (param $digits i32) (param $count i32) (param $point i32) (result i32)
    (local $__defer_0 i32)
    (local $chars i32)
    (local $__t0 i32)
    (local $at i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $i i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__range_cursor_2 i64)
    (local $__range_bound_2 i64)
    (local $__range_step_2 i64)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local $__t15 i32)
    (local $whole i32)
    (local $__range_cursor_5 i64)
    (local $__range_bound_5 i64)
    (local $__range_step_5 i64)
    (local $__t16 i32)
    (local $__t17 i32)
    (local $__t18 i32)
    (local $__t19 i32)
    (local $__t20 i32)
    (local $__t21 i32)
    (local $__t22 i32)
    (local $__t23 i32)
    (local $__range_cursor_7 i64)
    (local $__range_bound_7 i64)
    (local $__range_step_7 i64)
    (local $__t24 i32)
    (local $__t25 i32)
    (local $__t26 i32)
    (local $__t27 i32)
    (local $__t28 i32)
    (local $__t29 i32)
    (local $__t30 i32)
    (local $__t31 i32)
    (local $__t32 i32)
    (local $__t33 i32)
    (local $__t34 i32)
    (local $__t35 i32)
    (local $__t36 i32)
    (local $__t37 i32)
    (local $__t38 i32)
    (local $__range_cursor_10 i64)
    (local $__range_bound_10 i64)
    (local $__range_step_10 i64)
    (local $__t39 i32)
    (local $__t40 i32)
    (local $__t41 i32)
    (local $__t42 i32)
    (local $__t43 i32)
    (local $__t44 i32)
    (local $__t45 i32)
    (local $__t46 i32)
    (local $__t47 i32)
    (local $__t48 i32)
    (local.set $chars (block (result i32)
  (local.set $__t0 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.add (local.get $count) (i32.const 12)) (i32.const 4)))))
  (i32.store (local.get $__t0) (i32.add (local.get $count) (i32.const 12)))
  (local.get $__t0)))
    (local.set $__defer_0 (i32.add (local.get $__defer_0) (i32.const 1)))
    (local.set $at (i32.const 0))
    (if (local.get $negative)
      (then
        (i32.store (block (result i32) (local.set $__t1 (local.get $chars)) (local.set $__t2 (local.get $at)) (if (i32.ge_u (local.get $__t2) (i32.load (local.get $__t1))) (then unreachable)) (i32.add (i32.add (local.get $__t1) (i32.const 4)) (i32.mul (local.get $__t2) (i32.const 4)))) (i32.const 45))
        (local.set $at (i32.add (local.get $at) (i32.const 1)))
      ))
    (if (if (result i32) (i32.ge_s (local.get $point) (i32.const -3)) (then (i32.lt_s (local.get $point) (i32.const 7))) (else (i32.const 0)))
      (then
        (if (i32.lt_s (local.get $point) (i32.const 0))
          (then
            (i32.store (block (result i32) (local.set $__t3 (local.get $chars)) (local.set $__t4 (local.get $at)) (if (i32.ge_u (local.get $__t4) (i32.load (local.get $__t3))) (then unreachable)) (i32.add (i32.add (local.get $__t3) (i32.const 4)) (i32.mul (local.get $__t4) (i32.const 4)))) (i32.const 48))
            (i32.store (block (result i32) (local.set $__t5 (local.get $chars)) (local.set $__t6 (i32.add (local.get $at) (i32.const 1))) (if (i32.ge_u (local.get $__t6) (i32.load (local.get $__t5))) (then unreachable)) (i32.add (i32.add (local.get $__t5) (i32.const 4)) (i32.mul (local.get $__t6) (i32.const 4)))) (i32.const 46))
            (local.set $at (i32.add (local.get $at) (i32.const 2)))
            (local.set $__range_cursor_0 (i64.extend_i32_s (i32.const 0)))
            (local.set $__range_bound_0 (i64.extend_i32_s (i32.sub (i32.sub (i32.const 0) (local.get $point)) (i32.const 1))))
            (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
            (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
            (block $brk_1
              (loop $loop_1
                (br_if $brk_1 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
                (block $cont_1
                  (i32.store (block (result i32) (local.set $__t7 (local.get $chars)) (local.set $__t8 (local.get $at)) (if (i32.ge_u (local.get $__t8) (i32.load (local.get $__t7))) (then unreachable)) (i32.add (i32.add (local.get $__t7) (i32.const 4)) (i32.mul (local.get $__t8) (i32.const 4)))) (i32.const 48))
                  (local.set $at (i32.add (local.get $at) (i32.const 1)))
                )
                (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
                (br $loop_1)
              )
            )
            (local.set $__range_cursor_2 (i64.extend_i32_s (i32.const 0)))
            (local.set $__range_bound_2 (i64.extend_i32_s (local.get $count)))
            (local.set $__range_step_2 (i64.extend_i32_s (i32.const 1)))
            (if (i64.le_s (local.get $__range_step_2) (i64.const 0)) (then unreachable))
            (block $brk_3
              (loop $loop_3
                (br_if $brk_3 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_2))) (i64.lt_s (local.get $__range_cursor_2) (local.get $__range_bound_2)))))
                (block $cont_3
                  (i32.store (block (result i32) (local.set $__t9 (local.get $chars)) (local.set $__t10 (local.get $at)) (if (i32.ge_u (local.get $__t10) (i32.load (local.get $__t9))) (then unreachable)) (i32.add (i32.add (local.get $__t9) (i32.const 4)) (i32.mul (local.get $__t10) (i32.const 4)))) (call $chr (i32.add (i32.const 48) (i32.load (block (result i32) (local.set $__t11 (local.get $digits)) (local.set $__t12 (local.get $i)) (if (i32.ge_u (local.get $__t12) (i32.load (local.get $__t11))) (then unreachable)) (i32.add (i32.add (local.get $__t11) (i32.const 4)) (i32.mul (local.get $__t12) (i32.const 4))))))))
                  (local.set $at (i32.add (local.get $at) (i32.const 1)))
                )
                (local.set $__range_cursor_2 (i64.add (local.get $__range_cursor_2) (local.get $__range_step_2)))
                (br $loop_3)
              )
            )
            (local.set $__t15 (call $_charsText (local.get $chars) (i32.const 0) (local.get $at)))
            (block $defer_done_4 (loop $defer_next_4
            (br_if $defer_done_4 (i32.eqz (local.get $__defer_0)))
            (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
            (drop (block (result i32) (call $__azora_drop_pack_0 (block (result i32) (local.set $__t14 (local.get $chars)) (local.set $chars (i32.const 0)) (local.get $__t14))) (i32.const 0)))
            (br $defer_next_4)))
            (return (local.get $__t15))
          ))
        (local.set $whole (i32.add (local.get $point) (i32.const 1)))
        (local.set $__range_cursor_5 (i64.extend_i32_s (i32.const 0)))
        (local.set $__range_bound_5 (i64.extend_i32_s (local.get $whole)))
        (local.set $__range_step_5 (i64.extend_i32_s (i32.const 1)))
        (if (i64.le_s (local.get $__range_step_5) (i64.const 0)) (then unreachable))
        (block $brk_6
          (loop $loop_6
            (br_if $brk_6 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_5))) (i64.lt_s (local.get $__range_cursor_5) (local.get $__range_bound_5)))))
            (block $cont_6
              (i32.store (block (result i32) (local.set $__t16 (local.get $chars)) (local.set $__t17 (local.get $at)) (if (i32.ge_u (local.get $__t17) (i32.load (local.get $__t16))) (then unreachable)) (i32.add (i32.add (local.get $__t16) (i32.const 4)) (i32.mul (local.get $__t17) (i32.const 4)))) (if (result i32) (i32.lt_s (local.get $i) (local.get $count)) (then (call $chr (i32.add (i32.const 48) (i32.load (block (result i32) (local.set $__t18 (local.get $digits)) (local.set $__t19 (local.get $i)) (if (i32.ge_u (local.get $__t19) (i32.load (local.get $__t18))) (then unreachable)) (i32.add (i32.add (local.get $__t18) (i32.const 4)) (i32.mul (local.get $__t19) (i32.const 4)))))))) (else (i32.const 48))))
              (local.set $at (i32.add (local.get $at) (i32.const 1)))
            )
            (local.set $__range_cursor_5 (i64.add (local.get $__range_cursor_5) (local.get $__range_step_5)))
            (br $loop_6)
          )
        )
        (i32.store (block (result i32) (local.set $__t20 (local.get $chars)) (local.set $__t21 (local.get $at)) (if (i32.ge_u (local.get $__t21) (i32.load (local.get $__t20))) (then unreachable)) (i32.add (i32.add (local.get $__t20) (i32.const 4)) (i32.mul (local.get $__t21) (i32.const 4)))) (i32.const 46))
        (local.set $at (i32.add (local.get $at) (i32.const 1)))
        (if (i32.le_s (local.get $count) (local.get $whole))
          (then
            (i32.store (block (result i32) (local.set $__t22 (local.get $chars)) (local.set $__t23 (local.get $at)) (if (i32.ge_u (local.get $__t23) (i32.load (local.get $__t22))) (then unreachable)) (i32.add (i32.add (local.get $__t22) (i32.const 4)) (i32.mul (local.get $__t23) (i32.const 4)))) (i32.const 48))
            (local.set $at (i32.add (local.get $at) (i32.const 1)))
          ))
        (local.set $__range_cursor_7 (i64.extend_i32_s (local.get $whole)))
        (local.set $__range_bound_7 (i64.extend_i32_s (local.get $count)))
        (local.set $__range_step_7 (i64.extend_i32_s (i32.const 1)))
        (if (i64.le_s (local.get $__range_step_7) (i64.const 0)) (then unreachable))
        (block $brk_8
          (loop $loop_8
            (br_if $brk_8 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_7))) (i64.lt_s (local.get $__range_cursor_7) (local.get $__range_bound_7)))))
            (block $cont_8
              (i32.store (block (result i32) (local.set $__t24 (local.get $chars)) (local.set $__t25 (local.get $at)) (if (i32.ge_u (local.get $__t25) (i32.load (local.get $__t24))) (then unreachable)) (i32.add (i32.add (local.get $__t24) (i32.const 4)) (i32.mul (local.get $__t25) (i32.const 4)))) (call $chr (i32.add (i32.const 48) (i32.load (block (result i32) (local.set $__t26 (local.get $digits)) (local.set $__t27 (local.get $i)) (if (i32.ge_u (local.get $__t27) (i32.load (local.get $__t26))) (then unreachable)) (i32.add (i32.add (local.get $__t26) (i32.const 4)) (i32.mul (local.get $__t27) (i32.const 4))))))))
              (local.set $at (i32.add (local.get $at) (i32.const 1)))
            )
            (local.set $__range_cursor_7 (i64.add (local.get $__range_cursor_7) (local.get $__range_step_7)))
            (br $loop_8)
          )
        )
        (local.set $__t30 (call $_charsText (local.get $chars) (i32.const 0) (local.get $at)))
        (block $defer_done_9 (loop $defer_next_9
        (br_if $defer_done_9 (i32.eqz (local.get $__defer_0)))
        (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
        (drop (block (result i32) (call $__azora_drop_pack_0 (block (result i32) (local.set $__t29 (local.get $chars)) (local.set $chars (i32.const 0)) (local.get $__t29))) (i32.const 0)))
        (br $defer_next_9)))
        (return (local.get $__t30))
      ))
    (i32.store (block (result i32) (local.set $__t31 (local.get $chars)) (local.set $__t32 (local.get $at)) (if (i32.ge_u (local.get $__t32) (i32.load (local.get $__t31))) (then unreachable)) (i32.add (i32.add (local.get $__t31) (i32.const 4)) (i32.mul (local.get $__t32) (i32.const 4)))) (call $chr (i32.add (i32.const 48) (i32.load (block (result i32) (local.set $__t33 (local.get $digits)) (local.set $__t34 (i32.const 0)) (if (i32.ge_u (local.get $__t34) (i32.load (local.get $__t33))) (then unreachable)) (i32.add (i32.add (local.get $__t33) (i32.const 4)) (i32.mul (local.get $__t34) (i32.const 4))))))))
    (i32.store (block (result i32) (local.set $__t35 (local.get $chars)) (local.set $__t36 (i32.add (local.get $at) (i32.const 1))) (if (i32.ge_u (local.get $__t36) (i32.load (local.get $__t35))) (then unreachable)) (i32.add (i32.add (local.get $__t35) (i32.const 4)) (i32.mul (local.get $__t36) (i32.const 4)))) (i32.const 46))
    (local.set $at (i32.add (local.get $at) (i32.const 2)))
    (if (i32.eq (local.get $count) (i32.const 1))
      (then
        (i32.store (block (result i32) (local.set $__t37 (local.get $chars)) (local.set $__t38 (local.get $at)) (if (i32.ge_u (local.get $__t38) (i32.load (local.get $__t37))) (then unreachable)) (i32.add (i32.add (local.get $__t37) (i32.const 4)) (i32.mul (local.get $__t38) (i32.const 4)))) (i32.const 48))
        (local.set $at (i32.add (local.get $at) (i32.const 1)))
      ))
    (local.set $__range_cursor_10 (i64.extend_i32_s (i32.const 1)))
    (local.set $__range_bound_10 (i64.extend_i32_s (local.get $count)))
    (local.set $__range_step_10 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_10) (i64.const 0)) (then unreachable))
    (block $brk_11
      (loop $loop_11
        (br_if $brk_11 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_10))) (i64.lt_s (local.get $__range_cursor_10) (local.get $__range_bound_10)))))
        (block $cont_11
          (i32.store (block (result i32) (local.set $__t39 (local.get $chars)) (local.set $__t40 (local.get $at)) (if (i32.ge_u (local.get $__t40) (i32.load (local.get $__t39))) (then unreachable)) (i32.add (i32.add (local.get $__t39) (i32.const 4)) (i32.mul (local.get $__t40) (i32.const 4)))) (call $chr (i32.add (i32.const 48) (i32.load (block (result i32) (local.set $__t41 (local.get $digits)) (local.set $__t42 (local.get $i)) (if (i32.ge_u (local.get $__t42) (i32.load (local.get $__t41))) (then unreachable)) (i32.add (i32.add (local.get $__t41) (i32.const 4)) (i32.mul (local.get $__t42) (i32.const 4))))))))
          (local.set $at (i32.add (local.get $at) (i32.const 1)))
        )
        (local.set $__range_cursor_10 (i64.add (local.get $__range_cursor_10) (local.get $__range_step_10)))
        (br $loop_11)
      )
    )
    (local.set $__t45 (block (result i32) (local.set $__t48 (call $__str_concat (call $_charsText (local.get $chars) (i32.const 0) (local.get $at)) (block (result i32) (local.set $__t47 (call $__str_concat (i32.const 1060) (local.tee $__t46 (call $__int_to_str (local.get $point))))) (call $__free (local.get $__t46)) (local.get $__t47)))) (call $__free (local.get $__t47)) (local.get $__t48)))
    (block $defer_done_12 (loop $defer_next_12
    (br_if $defer_done_12 (i32.eqz (local.get $__defer_0)))
    (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_0 (block (result i32) (local.set $__t44 (local.get $chars)) (local.set $chars (i32.const 0)) (local.get $__t44))) (i32.const 0)))
    (br $defer_next_12)))
    (return (local.get $__t45))
  )
  (func $_realText (param $negative i32) (param $mantissa i64) (param $exponent i32) (param $precision i32) (param $least i32) (result i32)
    (local $__defer_0 i32)
    (local $__defer_1 i32)
    (local $__defer_2 i32)
    (local $__defer_3 i32)
    (local $__defer_4 i32)
    (local $__defer_5 i32)
    (local $__defer_6 i32)
    (local $__defer_7 i32)
    (local $__defer_8 i32)
    (local $__defer_9 i32)
    (local $even i32)
    (local $shift i32)
    (local $__t0 i64)
    (local $up i32)
    (local $down i32)
    (local $r i32)
    (local $s i32)
    (local $mPlus i32)
    (local $mMinus i32)
    (local $bits i32)
    (local $rest i64)
    (local $binary i32)
    (local $k i32)
    (local $scratch i32)
    (local $reach i32)
    (local $digits i32)
    (local $__t1 i32)
    (local $count i32)
    (local $digit i32)
    (local $low i32)
    (local $below i32)
    (local $high i32)
    (local $above i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $last i32)
    (local $half i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $point i32)
    (local $tenR i32)
    (local $remainder i32)
    (local $t i32)
    (local $ts i32)
    (local $tenMinus i32)
    (local $lowReach i32)
    (local $highReach i32)
    (local $two i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local $__t15 i32)
    (local $__t16 i32)
    (local $__t17 i32)
    (local $__t18 i32)
    (local $__t19 i32)
    (local $__t20 i32)
    (local $__t21 i32)
    (local $__t22 i32)
    (local $__t23 i32)
    (local $__t24 i32)
    (local $__t25 i32)
    (local $__t26 i32)
    (local $__t27 i32)
    (local $__t28 i32)
    (local $__t29 i32)
    (local $__t30 i32)
    (local $__t31 i32)
    (local $__t32 i32)
    (local $__t33 i32)
    (local $__t34 i32)
    (local $__t35 i32)
    (local $__t36 i32)
    (local $__t37 i32)
    (local $__t38 i32)
    (local $__t39 i32)
    (local $__t40 i32)
    (local $__t41 i32)
    (local $__t42 i32)
    (local.set $even (i64.eq (i64.rem_u (local.get $mantissa) (i64.const 2)) (i64.const 0)))
    (local.set $shift (if (result i32) (if (result i32) (i64.eq (local.get $mantissa) (i64.shl (i64.const 1) (block (result i64) (local.set $__t0 (i64.extend_i32_s (i32.sub (local.get $precision) (i32.const 1)))) (if (i64.ge_u (local.get $__t0) (i64.const 64)) (then unreachable)) (local.get $__t0)))) (then (i32.gt_s (local.get $exponent) (local.get $least))) (else (i32.const 0))) (then (i32.const 2)) (else (i32.const 1))))
    (local.set $up (if (result i32) (i32.gt_s (local.get $exponent) (i32.const 0)) (then (local.get $exponent)) (else (i32.const 0))))
    (local.set $down (if (result i32) (i32.lt_s (local.get $exponent) (i32.const 0)) (then (i32.sub (i32.const 0) (local.get $exponent))) (else (i32.const 0))))
    (local.set $r (call $_bigOf (local.get $mantissa)))
    (local.set $__defer_0 (i32.add (local.get $__defer_0) (i32.const 1)))
    (drop (block (result i32) (call $_bigShift (local.get $r) (i32.add (local.get $up) (local.get $shift))) (i32.const 0)))
    (local.set $s (call $_bigOf (i64.const 1)))
    (local.set $__defer_1 (i32.add (local.get $__defer_1) (i32.const 1)))
    (drop (block (result i32) (call $_bigShift (local.get $s) (i32.add (local.get $shift) (local.get $down))) (i32.const 0)))
    (local.set $mPlus (call $_bigOf (i64.const 1)))
    (local.set $__defer_2 (i32.add (local.get $__defer_2) (i32.const 1)))
    (drop (block (result i32) (call $_bigShift (local.get $mPlus) (i32.sub (i32.add (local.get $up) (local.get $shift)) (i32.const 1))) (i32.const 0)))
    (local.set $mMinus (call $_bigOf (i64.const 1)))
    (local.set $__defer_3 (i32.add (local.get $__defer_3) (i32.const 1)))
    (drop (block (result i32) (call $_bigShift (local.get $mMinus) (local.get $up)) (i32.const 0)))
    (local.set $bits (i32.const 0))
    (local.set $rest (local.get $mantissa))
    (block $brk_0
      (loop $loop_0
        (br_if $brk_0 (i32.eqz (i64.ne (local.get $rest) (i64.const 0))))
        (local.set $bits (i32.add (local.get $bits) (i32.const 1)))
        (local.set $rest (i64.shr_u (local.get $rest) (i64.const 1)))
        (br $loop_0)
      )
    )
    (local.set $binary (i32.mul (i32.sub (i32.add (local.get $exponent) (local.get $bits)) (i32.const 1)) (i32.const 1233)))
    (local.set $k (i32.add (if (result i32) (i32.ge_s (local.get $binary) (i32.const 0)) (then (i32.div_s (local.get $binary) (i32.const 4096))) (else (i32.sub (i32.const 0) (i32.div_s (i32.sub (i32.const 4095) (local.get $binary)) (i32.const 4096))))) (i32.const 1)))
    (if (i32.ge_s (local.get $k) (i32.const 0))
      (then
        (drop (block (result i32) (call $_bigMultiplyByPowerOf10 (local.get $s) (local.get $k)) (i32.const 0)))
      )
      (else
        (drop (block (result i32) (call $_bigMultiplyByPowerOf10 (local.get $r) (i32.sub (i32.const 0) (local.get $k))) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiplyByPowerOf10 (local.get $mPlus) (i32.sub (i32.const 0) (local.get $k))) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiplyByPowerOf10 (local.get $mMinus) (i32.sub (i32.const 0) (local.get $k))) (i32.const 0)))
      ))
    (local.set $scratch (call $_bigOf (i64.const 0)))
    (local.set $__defer_4 (i32.add (local.get $__defer_4) (i32.const 1)))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (i32.const 1)))
        (drop (block (result i32) (call $_bigSum (local.get $scratch) (local.get $r) (local.get $mPlus)) (i32.const 0)))
        (local.set $reach (call $_bigCompare (local.get $scratch) (local.get $s)))
        (if (if (result i32) (i32.lt_s (local.get $reach) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (i32.eqz (local.get $even)) (then (i32.eq (local.get $reach) (i32.const 0))) (else (i32.const 0)))))
          (then
            (br $brk_1)
          ))
        (drop (block (result i32) (call $_bigMultiply (local.get $s) (i64.const 10)) (i32.const 0)))
        (local.set $k (i32.add (local.get $k) (i32.const 1)))
        (br $loop_1)
      )
    )
    (block $brk_2
      (loop $loop_2
        (br_if $brk_2 (i32.eqz (i32.const 1)))
        (drop (block (result i32) (call $_bigSum (local.get $scratch) (local.get $r) (local.get $mPlus)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $scratch) (i64.const 10)) (i32.const 0)))
        (local.set $reach (call $_bigCompare (local.get $scratch) (local.get $s)))
        (if (if (result i32) (i32.gt_s (local.get $reach) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (local.get $even) (then (i32.eq (local.get $reach) (i32.const 0))) (else (i32.const 0)))))
          (then
            (br $brk_2)
          ))
        (drop (block (result i32) (call $_bigMultiply (local.get $r) (i64.const 10)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $mPlus) (i64.const 10)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $mMinus) (i64.const 10)) (i32.const 0)))
        (local.set $k (i32.sub (local.get $k) (i32.const 1)))
        (br $loop_2)
      )
    )
    (local.set $digits (block (result i32)
  (local.set $__t1 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.const 20) (i32.const 4)))))
  (i32.store (local.get $__t1) (i32.const 20))
  (local.get $__t1)))
    (local.set $__defer_5 (i32.add (local.get $__defer_5) (i32.const 1)))
    (local.set $count (i32.const 0))
    (local.set $digit (i32.const 0))
    (block $brk_3
      (loop $loop_3
        (br_if $brk_3 (i32.eqz (i32.const 1)))
        (drop (block (result i32) (call $_bigMultiply (local.get $r) (i64.const 10)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $mPlus) (i64.const 10)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $mMinus) (i64.const 10)) (i32.const 0)))
        (local.set $digit (i32.const 0))
        (block $brk_4
          (loop $loop_4
            (br_if $brk_4 (i32.eqz (i32.ge_s (call $_bigCompare (local.get $r) (local.get $s)) (i32.const 0))))
            (drop (block (result i32) (call $_bigSubtract (local.get $r) (local.get $s)) (i32.const 0)))
            (local.set $digit (i32.add (local.get $digit) (i32.const 1)))
            (br $loop_4)
          )
        )
        (local.set $low (call $_bigCompare (local.get $r) (local.get $mMinus)))
        (local.set $below (if (result i32) (i32.lt_s (local.get $low) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (local.get $even) (then (i32.eq (local.get $low) (i32.const 0))) (else (i32.const 0))))))
        (drop (block (result i32) (call $_bigSum (local.get $scratch) (local.get $r) (local.get $mPlus)) (i32.const 0)))
        (local.set $high (call $_bigCompare (local.get $scratch) (local.get $s)))
        (local.set $above (if (result i32) (i32.gt_s (local.get $high) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (local.get $even) (then (i32.eq (local.get $high) (i32.const 0))) (else (i32.const 0))))))
        (if (if (result i32) (i32.eqz (local.get $below)) (then (i32.eqz (local.get $above))) (else (i32.const 0)))
          (then
            (i32.store (block (result i32) (local.set $__t2 (local.get $digits)) (local.set $__t3 (local.get $count)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 4)))) (local.get $digit))
            (local.set $count (i32.add (local.get $count) (i32.const 1)))
            (br $loop_3)
          ))
        (local.set $last (local.get $digit))
        (if (if (result i32) (local.get $above) (then (i32.eqz (local.get $below))) (else (i32.const 0)))
          (then
            (local.set $last (i32.add (local.get $digit) (i32.const 1)))
          ))
        (if (if (result i32) (local.get $above) (then (local.get $below)) (else (i32.const 0)))
          (then
            (drop (block (result i32) (call $_bigSet (local.get $scratch) (local.get $r)) (i32.const 0)))
            (drop (block (result i32) (call $_bigMultiply (local.get $scratch) (i64.const 2)) (i32.const 0)))
            (local.set $half (call $_bigCompare (local.get $scratch) (local.get $s)))
            (if (if (result i32) (i32.gt_s (local.get $half) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (i32.eq (local.get $half) (i32.const 0)) (then (i32.eq (i32.rem_s (local.get $digit) (i32.const 2)) (i32.const 1))) (else (i32.const 0)))))
              (then
                (local.set $last (i32.add (local.get $digit) (i32.const 1)))
              ))
          ))
        (i32.store (block (result i32) (local.set $__t4 (local.get $digits)) (local.set $__t5 (local.get $count)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 4)))) (local.get $last))
        (local.set $count (i32.add (local.get $count) (i32.const 1)))
        (br $brk_3)
        (br $loop_3)
      )
    )
    (local.set $point (i32.sub (local.get $k) (i32.const 1)))
    (if (i32.eq (local.get $count) (i32.const 1))
      (then
        (local.set $tenR (call $_bigOf (i64.const 0)))
        (local.set $__defer_6 (i32.add (local.get $__defer_6) (i32.const 1)))
        (drop (block (result i32) (call $_bigSet (local.get $tenR) (local.get $r)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $tenR) (i64.const 10)) (i32.const 0)))
        (local.set $remainder (call $_bigOf (i64.const 0)))
        (local.set $__defer_7 (i32.add (local.get $__defer_7) (i32.const 1)))
        (drop (block (result i32) (call $_bigSet (local.get $remainder) (local.get $tenR)) (i32.const 0)))
        (local.set $t (i32.const 0))
        (block $brk_5
          (loop $loop_5
            (br_if $brk_5 (i32.eqz (i32.ge_s (call $_bigCompare (local.get $remainder) (local.get $s)) (i32.const 0))))
            (drop (block (result i32) (call $_bigSubtract (local.get $remainder) (local.get $s)) (i32.const 0)))
            (local.set $t (i32.add (local.get $t) (i32.const 1)))
            (br $loop_5)
          )
        )
        (drop (block (result i32) (call $_bigMultiply (local.get $remainder) (i64.const 2)) (i32.const 0)))
        (local.set $half (call $_bigCompare (local.get $remainder) (local.get $s)))
        (if (if (result i32) (i32.gt_s (local.get $half) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (i32.eq (local.get $half) (i32.const 0)) (then (i32.eq (i32.rem_s (local.get $t) (i32.const 2)) (i32.const 1))) (else (i32.const 0)))))
          (then
            (local.set $t (i32.add (local.get $t) (i32.const 1)))
          ))
        (local.set $ts (call $_bigOf (i64.const 0)))
        (local.set $__defer_8 (i32.add (local.get $__defer_8) (i32.const 1)))
        (drop (block (result i32) (call $_bigSet (local.get $ts) (local.get $s)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $ts) (i64.extend_i32_s (local.get $t))) (i32.const 0)))
        (local.set $tenMinus (call $_bigOf (i64.const 0)))
        (local.set $__defer_9 (i32.add (local.get $__defer_9) (i32.const 1)))
        (drop (block (result i32) (call $_bigSet (local.get $tenMinus) (local.get $mMinus)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $tenMinus) (i64.const 10)) (i32.const 0)))
        (drop (block (result i32) (call $_bigSum (local.get $scratch) (local.get $ts) (local.get $tenMinus)) (i32.const 0)))
        (local.set $lowReach (call $_bigCompare (local.get $tenR) (local.get $scratch)))
        (drop (block (result i32) (call $_bigSum (local.get $scratch) (local.get $r) (local.get $mPlus)) (i32.const 0)))
        (drop (block (result i32) (call $_bigMultiply (local.get $scratch) (i64.const 10)) (i32.const 0)))
        (local.set $highReach (call $_bigCompare (local.get $ts) (local.get $scratch)))
        (if (if (result i32) (if (result i32) (i32.lt_s (local.get $lowReach) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (local.get $even) (then (i32.eq (local.get $lowReach) (i32.const 0))) (else (i32.const 0))))) (then (if (result i32) (i32.lt_s (local.get $highReach) (i32.const 0)) (then (i32.const 1)) (else (if (result i32) (local.get $even) (then (i32.eq (local.get $highReach) (i32.const 0))) (else (i32.const 0)))))) (else (i32.const 0)))
          (then
            (local.set $two (i32.add (i32.mul (local.get $digit) (i32.const 10)) (local.get $t)))
            (if (i32.eq (local.get $two) (i32.const 100))
              (then
                (i32.store (block (result i32) (local.set $__t6 (local.get $digits)) (local.set $__t7 (i32.const 0)) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 4)))) (i32.const 1))
                (local.set $point (i32.add (local.get $point) (i32.const 1)))
              )
              (else
                (if (i32.eq (i32.rem_s (local.get $two) (i32.const 10)) (i32.const 0))
                  (then
                    (i32.store (block (result i32) (local.set $__t8 (local.get $digits)) (local.set $__t9 (i32.const 0)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 4)))) (i32.div_s (local.get $two) (i32.const 10)))
                  )
                  (else
                    (i32.store (block (result i32) (local.set $__t10 (local.get $digits)) (local.set $__t11 (i32.const 0)) (if (i32.ge_u (local.get $__t11) (i32.load (local.get $__t10))) (then unreachable)) (i32.add (i32.add (local.get $__t10) (i32.const 4)) (i32.mul (local.get $__t11) (i32.const 4)))) (i32.div_s (local.get $two) (i32.const 10)))
                    (i32.store (block (result i32) (local.set $__t12 (local.get $digits)) (local.set $__t13 (i32.const 1)) (if (i32.ge_u (local.get $__t13) (i32.load (local.get $__t12))) (then unreachable)) (i32.add (i32.add (local.get $__t12) (i32.const 4)) (i32.mul (local.get $__t13) (i32.const 4)))) (i32.rem_s (local.get $two) (i32.const 10)))
                    (local.set $count (i32.const 2))
                  ))
              ))
          ))
        (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t15 (local.get $tenMinus)) (local.set $tenMinus (i32.const 0)) (local.get $__t15))) (i32.const 0)))
        (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t17 (local.get $ts)) (local.set $ts (i32.const 0)) (local.get $__t17))) (i32.const 0)))
        (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t19 (local.get $remainder)) (local.set $remainder (i32.const 0)) (local.get $__t19))) (i32.const 0)))
        (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t21 (local.get $tenR)) (local.set $tenR (i32.const 0)) (local.get $__t21))) (i32.const 0)))
      ))
    (local.set $__t42 (call $_decimalLayout (local.get $negative) (local.get $digits) (local.get $count) (local.get $point)))
    (block $defer_done_6 (loop $defer_next_6
    (br_if $defer_done_6 (i32.eqz (local.get $__defer_9)))
    (local.set $__defer_9 (i32.sub (local.get $__defer_9) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t23 (local.get $tenMinus)) (local.set $tenMinus (i32.const 0)) (local.get $__t23))) (i32.const 0)))
    (br $defer_next_6)))
    (block $defer_done_7 (loop $defer_next_7
    (br_if $defer_done_7 (i32.eqz (local.get $__defer_8)))
    (local.set $__defer_8 (i32.sub (local.get $__defer_8) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t25 (local.get $ts)) (local.set $ts (i32.const 0)) (local.get $__t25))) (i32.const 0)))
    (br $defer_next_7)))
    (block $defer_done_8 (loop $defer_next_8
    (br_if $defer_done_8 (i32.eqz (local.get $__defer_7)))
    (local.set $__defer_7 (i32.sub (local.get $__defer_7) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t27 (local.get $remainder)) (local.set $remainder (i32.const 0)) (local.get $__t27))) (i32.const 0)))
    (br $defer_next_8)))
    (block $defer_done_9 (loop $defer_next_9
    (br_if $defer_done_9 (i32.eqz (local.get $__defer_6)))
    (local.set $__defer_6 (i32.sub (local.get $__defer_6) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t29 (local.get $tenR)) (local.set $tenR (i32.const 0)) (local.get $__t29))) (i32.const 0)))
    (br $defer_next_9)))
    (block $defer_done_10 (loop $defer_next_10
    (br_if $defer_done_10 (i32.eqz (local.get $__defer_5)))
    (local.set $__defer_5 (i32.sub (local.get $__defer_5) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_2 (block (result i32) (local.set $__t31 (local.get $digits)) (local.set $digits (i32.const 0)) (local.get $__t31))) (i32.const 0)))
    (br $defer_next_10)))
    (block $defer_done_11 (loop $defer_next_11
    (br_if $defer_done_11 (i32.eqz (local.get $__defer_4)))
    (local.set $__defer_4 (i32.sub (local.get $__defer_4) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t33 (local.get $scratch)) (local.set $scratch (i32.const 0)) (local.get $__t33))) (i32.const 0)))
    (br $defer_next_11)))
    (block $defer_done_12 (loop $defer_next_12
    (br_if $defer_done_12 (i32.eqz (local.get $__defer_3)))
    (local.set $__defer_3 (i32.sub (local.get $__defer_3) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t35 (local.get $mMinus)) (local.set $mMinus (i32.const 0)) (local.get $__t35))) (i32.const 0)))
    (br $defer_next_12)))
    (block $defer_done_13 (loop $defer_next_13
    (br_if $defer_done_13 (i32.eqz (local.get $__defer_2)))
    (local.set $__defer_2 (i32.sub (local.get $__defer_2) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t37 (local.get $mPlus)) (local.set $mPlus (i32.const 0)) (local.get $__t37))) (i32.const 0)))
    (br $defer_next_13)))
    (block $defer_done_14 (loop $defer_next_14
    (br_if $defer_done_14 (i32.eqz (local.get $__defer_1)))
    (local.set $__defer_1 (i32.sub (local.get $__defer_1) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t39 (local.get $s)) (local.set $s (i32.const 0)) (local.get $__t39))) (i32.const 0)))
    (br $defer_next_14)))
    (block $defer_done_15 (loop $defer_next_15
    (br_if $defer_done_15 (i32.eqz (local.get $__defer_0)))
    (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t41 (local.get $r)) (local.set $r (i32.const 0)) (local.get $__t41))) (i32.const 0)))
    (br $defer_next_15)))
    (return (local.get $__t42))
  )
  (func $_charsText (param $chars i32) (param $start i32) (param $end i32) (result i32)
    (local $__defer_0 i32)
    (local $part i32)
    (local $__t0 i32)
    (local $k i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local.set $part (block (result i32)
  (local.set $__t0 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.sub (local.get $end) (local.get $start)) (i32.const 4)))))
  (i32.store (local.get $__t0) (i32.sub (local.get $end) (local.get $start)))
  (local.get $__t0)))
    (local.set $__defer_0 (i32.add (local.get $__defer_0) (i32.const 1)))
    (local.set $__range_cursor_0 (i64.extend_i32_s (local.get $start)))
    (local.set $__range_bound_0 (i64.extend_i32_s (local.get $end)))
    (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (block (result i32) (local.set $k (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
        (block $cont_1
          (i32.store (block (result i32) (local.set $__t1 (local.get $part)) (local.set $__t2 (i32.sub (local.get $k) (local.get $start))) (if (i32.ge_u (local.get $__t2) (i32.load (local.get $__t1))) (then unreachable)) (i32.add (i32.add (local.get $__t1) (i32.const 4)) (i32.mul (local.get $__t2) (i32.const 4)))) (i32.load (block (result i32) (local.set $__t3 (local.get $chars)) (local.set $__t4 (local.get $k)) (if (i32.ge_u (local.get $__t4) (i32.load (local.get $__t3))) (then unreachable)) (i32.add (i32.add (local.get $__t3) (i32.const 4)) (i32.mul (local.get $__t4) (i32.const 4))))))
        )
        (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
        (br $loop_1)
      )
    )
    (local.set $__t7 (call $fromChars (local.get $part)))
    (block $defer_done_2 (loop $defer_next_2
    (br_if $defer_done_2 (i32.eqz (local.get $__defer_0)))
    (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_0 (block (result i32) (local.set $__t6 (local.get $part)) (local.set $part (i32.const 0)) (local.get $__t6))) (i32.const 0)))
    (br $defer_next_2)))
    (return (local.get $__t7))
  )
  (func $_bigOf (param $value i64) (result i32)
    (local $__defer_0 i32)
    (local $big i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__owner_return_0 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local.set $big (block (result i32)
  (local.set $__t0 (call $__alloc (i32.add (i32.const 4) (i32.mul (i32.const 41) (i32.const 8)))))
  (i32.store (local.get $__t0) (i32.const 41))
  (local.get $__t0)))
    (local.set $__defer_0 (i32.add (local.get $__defer_0) (i32.const 1)))
    (i64.store (block (result i32) (local.set $__t1 (local.get $big)) (local.set $__t2 (i32.const 1)) (if (i32.ge_u (local.get $__t2) (i32.load (local.get $__t1))) (then unreachable)) (i32.add (i32.add (local.get $__t1) (i32.const 4)) (i32.mul (local.get $__t2) (i32.const 8)))) (i64.and (local.get $value) (i64.const 4294967295)))
    (i64.store (block (result i32) (local.set $__t3 (local.get $big)) (local.set $__t4 (i32.const 2)) (if (i32.ge_u (local.get $__t4) (i32.load (local.get $__t3))) (then unreachable)) (i32.add (i32.add (local.get $__t3) (i32.const 4)) (i32.mul (local.get $__t4) (i32.const 8)))) (i64.shr_u (local.get $value) (i64.const 32)))
    (i64.store (block (result i32) (local.set $__t5 (local.get $big)) (local.set $__t6 (i32.const 0)) (if (i32.ge_u (local.get $__t6) (i32.load (local.get $__t5))) (then unreachable)) (i32.add (i32.add (local.get $__t5) (i32.const 4)) (i32.mul (local.get $__t6) (i32.const 8)))) (i64.extend_i32_s (if (result i32) (i64.ne (i64.load (block (result i32) (local.set $__t7 (local.get $big)) (local.set $__t8 (i32.const 2)) (if (i32.ge_u (local.get $__t8) (i32.load (local.get $__t7))) (then unreachable)) (i32.add (i32.add (local.get $__t7) (i32.const 4)) (i32.mul (local.get $__t8) (i32.const 8))))) (i64.const 0)) (then (i32.const 2)) (else (if (result i32) (i64.ne (i64.load (block (result i32) (local.set $__t9 (local.get $big)) (local.set $__t10 (i32.const 1)) (if (i32.ge_u (local.get $__t10) (i32.load (local.get $__t9))) (then unreachable)) (i32.add (i32.add (local.get $__t9) (i32.const 4)) (i32.mul (local.get $__t10) (i32.const 8))))) (i64.const 0)) (then (i32.const 1)) (else (i32.const 0)))))))
    (local.set $__owner_return_0 (block (result i32) (local.set $__t11 (local.get $big)) (local.set $big (i32.const 0)) (local.get $__t11)))
    (local.set $__t14 (local.get $__owner_return_0))
    (block $defer_done_0 (loop $defer_next_0
    (br_if $defer_done_0 (i32.eqz (local.get $__defer_0)))
    (local.set $__defer_0 (i32.sub (local.get $__defer_0) (i32.const 1)))
    (drop (block (result i32) (call $__azora_drop_pack_1 (block (result i32) (local.set $__t13 (local.get $big)) (local.set $big (i32.const 0)) (local.get $__t13))) (i32.const 0)))
    (br $defer_next_0)))
    (return (local.get $__t14))
  )
  (func $_bigShift (param $big i32) (param $power i32)
    (local $used i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $words i32)
    (local $i i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $j i32)
    (local $__range_cursor_1 i64)
    (local $__range_bound_1 i64)
    (local $__range_step_1 i64)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i64)
    (local.set $used (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t0 (local.get $big)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8)))))))
    (if (i32.eq (local.get $used) (i32.const 0))
      (then
        (return)
      ))
    (local.set $words (i32.div_s (local.get $power) (i32.const 32)))
    (if (i32.gt_s (local.get $words) (i32.const 0))
      (then
        (local.set $i (local.get $used))
        (block $brk_0
          (loop $loop_0
            (br_if $brk_0 (i32.eqz (i32.ge_s (local.get $i) (i32.const 1))))
            (i64.store (block (result i32) (local.set $__t2 (local.get $big)) (local.set $__t3 (i32.add (local.get $i) (local.get $words))) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8)))) (i64.load (block (result i32) (local.set $__t4 (local.get $big)) (local.set $__t5 (local.get $i)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8))))))
            (local.set $i (i32.sub (local.get $i) (i32.const 1)))
            (br $loop_0)
          )
        )
        (local.set $__range_cursor_1 (i64.extend_i32_s (i32.const 1)))
        (local.set $__range_bound_1 (i64.extend_i32_s (i32.add (local.get $words) (i32.const 1))))
        (local.set $__range_step_1 (i64.extend_i32_s (i32.const 1)))
        (if (i64.le_s (local.get $__range_step_1) (i64.const 0)) (then unreachable))
        (block $brk_2
          (loop $loop_2
            (br_if $brk_2 (i32.eqz (block (result i32) (local.set $j (i32.wrap_i64 (local.get $__range_cursor_1))) (i64.lt_s (local.get $__range_cursor_1) (local.get $__range_bound_1)))))
            (block $cont_2
              (i64.store (block (result i32) (local.set $__t6 (local.get $big)) (local.set $__t7 (local.get $j)) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 8)))) (i64.const 0))
            )
            (local.set $__range_cursor_1 (i64.add (local.get $__range_cursor_1) (local.get $__range_step_1)))
            (br $loop_2)
          )
        )
        (i64.store (block (result i32) (local.set $__t8 (local.get $big)) (local.set $__t9 (i32.const 0)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 8)))) (i64.extend_i32_s (i32.add (local.get $used) (local.get $words))))
      ))
    (drop (block (result i32) (call $_bigMultiply (local.get $big) (i64.shl (i64.const 1) (block (result i64) (local.set $__t10 (i64.extend_i32_s (i32.rem_s (local.get $power) (i32.const 32)))) (if (i64.ge_u (local.get $__t10) (i64.const 64)) (then unreachable)) (local.get $__t10)))) (i32.const 0)))
  )
  (func $_bigMultiplyByPowerOf10 (param $big i32) (param $power i32)
    (local $left i32)
    (local $factor i64)
    (local $i i32)
    (local $__range_cursor_1 i64)
    (local $__range_bound_1 i64)
    (local $__range_step_1 i64)
    (local.set $left (local.get $power))
    (block $brk_0
      (loop $loop_0
        (br_if $brk_0 (i32.eqz (i32.ge_s (local.get $left) (i32.const 9))))
        (drop (block (result i32) (call $_bigMultiply (local.get $big) (i64.const 1000000000)) (i32.const 0)))
        (local.set $left (i32.sub (local.get $left) (i32.const 9)))
        (br $loop_0)
      )
    )
    (local.set $factor (i64.const 1))
    (local.set $__range_cursor_1 (i64.extend_i32_s (i32.const 0)))
    (local.set $__range_bound_1 (i64.extend_i32_s (local.get $left)))
    (local.set $__range_step_1 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_1) (i64.const 0)) (then unreachable))
    (block $brk_2
      (loop $loop_2
        (br_if $brk_2 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_1))) (i64.lt_s (local.get $__range_cursor_1) (local.get $__range_bound_1)))))
        (block $cont_2
          (local.set $factor (i64.mul (local.get $factor) (i64.const 10)))
        )
        (local.set $__range_cursor_1 (i64.add (local.get $__range_cursor_1) (local.get $__range_step_1)))
        (br $loop_2)
      )
    )
    (if (i64.ne (local.get $factor) (i64.const 1))
      (then
        (drop (block (result i32) (call $_bigMultiply (local.get $big) (local.get $factor)) (i32.const 0)))
      ))
  )
  (func $_bigSum (param $target i32) (param $a i32) (param $b i32)
    (local $used i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $carry i64)
    (local $i i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $sum i64)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local $__t15 i32)
    (local $__t16 i32)
    (local $__t17 i32)
    (local.set $used (if (result i32) (i64.gt_u (i64.load (block (result i32) (local.set $__t0 (local.get $a)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t2 (local.get $b)) (local.set $__t3 (i32.const 0)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8)))))) (then (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t4 (local.get $a)) (local.set $__t5 (i32.const 0)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8))))))) (else (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t6 (local.get $b)) (local.set $__t7 (i32.const 0)) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 8)))))))))
    (drop (block (result i32) (call $_bigUse (local.get $target) (local.get $used)) (i32.const 0)))
    (local.set $carry (i64.const 0))
    (local.set $__range_cursor_0 (i64.extend_i32_s (i32.const 1)))
    (local.set $__range_bound_0 (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
    (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
        (block $cont_1
          (local.set $sum (i64.add (i64.add (i64.load (block (result i32) (local.set $__t8 (local.get $a)) (local.set $__t9 (local.get $i)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t10 (local.get $b)) (local.set $__t11 (local.get $i)) (if (i32.ge_u (local.get $__t11) (i32.load (local.get $__t10))) (then unreachable)) (i32.add (i32.add (local.get $__t10) (i32.const 4)) (i32.mul (local.get $__t11) (i32.const 8)))))) (local.get $carry)))
          (i64.store (block (result i32) (local.set $__t12 (local.get $target)) (local.set $__t13 (local.get $i)) (if (i32.ge_u (local.get $__t13) (i32.load (local.get $__t12))) (then unreachable)) (i32.add (i32.add (local.get $__t12) (i32.const 4)) (i32.mul (local.get $__t13) (i32.const 8)))) (i64.and (local.get $sum) (i64.const 4294967295)))
          (local.set $carry (i64.shr_u (local.get $sum) (i64.const 32)))
        )
        (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
        (br $loop_1)
      )
    )
    (if (i64.ne (local.get $carry) (i64.const 0))
      (then
        (i64.store (block (result i32) (local.set $__t14 (local.get $target)) (local.set $__t15 (i32.add (local.get $used) (i32.const 1))) (if (i32.ge_u (local.get $__t15) (i32.load (local.get $__t14))) (then unreachable)) (i32.add (i32.add (local.get $__t14) (i32.const 4)) (i32.mul (local.get $__t15) (i32.const 8)))) (local.get $carry))
        (i64.store (block (result i32) (local.set $__t16 (local.get $target)) (local.set $__t17 (i32.const 0)) (if (i32.ge_u (local.get $__t17) (i32.load (local.get $__t16))) (then unreachable)) (i32.add (i32.add (local.get $__t16) (i32.const 4)) (i32.mul (local.get $__t17) (i32.const 8)))) (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
      ))
  )
  (func $_bigCompare (param $a i32) (param $b i32) (result i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $i i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local $__t15 i32)
    (local $__t16 i32)
    (local $__t17 i32)
    (if (i64.ne (i64.load (block (result i32) (local.set $__t0 (local.get $a)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t2 (local.get $b)) (local.set $__t3 (i32.const 0)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8))))))
      (then
        (if (i64.lt_u (i64.load (block (result i32) (local.set $__t4 (local.get $a)) (local.set $__t5 (i32.const 0)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t6 (local.get $b)) (local.set $__t7 (i32.const 0)) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 8))))))
          (then
            (return (i32.const -1))
          )
          (else
            (return (i32.const 1))
          ))
      ))
    (local.set $i (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t8 (local.get $a)) (local.set $__t9 (i32.const 0)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 8)))))))
    (block $brk_0
      (loop $loop_0
        (br_if $brk_0 (i32.eqz (i32.ge_s (local.get $i) (i32.const 1))))
        (if (i64.ne (i64.load (block (result i32) (local.set $__t10 (local.get $a)) (local.set $__t11 (local.get $i)) (if (i32.ge_u (local.get $__t11) (i32.load (local.get $__t10))) (then unreachable)) (i32.add (i32.add (local.get $__t10) (i32.const 4)) (i32.mul (local.get $__t11) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t12 (local.get $b)) (local.set $__t13 (local.get $i)) (if (i32.ge_u (local.get $__t13) (i32.load (local.get $__t12))) (then unreachable)) (i32.add (i32.add (local.get $__t12) (i32.const 4)) (i32.mul (local.get $__t13) (i32.const 8))))))
          (then
            (if (i64.lt_u (i64.load (block (result i32) (local.set $__t14 (local.get $a)) (local.set $__t15 (local.get $i)) (if (i32.ge_u (local.get $__t15) (i32.load (local.get $__t14))) (then unreachable)) (i32.add (i32.add (local.get $__t14) (i32.const 4)) (i32.mul (local.get $__t15) (i32.const 8))))) (i64.load (block (result i32) (local.set $__t16 (local.get $b)) (local.set $__t17 (local.get $i)) (if (i32.ge_u (local.get $__t17) (i32.load (local.get $__t16))) (then unreachable)) (i32.add (i32.add (local.get $__t16) (i32.const 4)) (i32.mul (local.get $__t17) (i32.const 8))))))
              (then
                (return (i32.const -1))
              )
              (else
                (return (i32.const 1))
              ))
          ))
        (local.set $i (i32.sub (local.get $i) (i32.const 1)))
        (br $loop_0)
      )
    )
    (return (i32.const 0))
  )
  (func $_bigMultiply (param $big i32) (param $factor i64)
    (local $used i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $carry i64)
    (local $i i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $product i64)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local.set $used (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t0 (local.get $big)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8)))))))
    (local.set $carry (i64.const 0))
    (local.set $__range_cursor_0 (i64.extend_i32_s (i32.const 1)))
    (local.set $__range_bound_0 (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
    (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
        (block $cont_1
          (local.set $product (i64.add (i64.mul (i64.load (block (result i32) (local.set $__t2 (local.get $big)) (local.set $__t3 (local.get $i)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8))))) (local.get $factor)) (local.get $carry)))
          (i64.store (block (result i32) (local.set $__t4 (local.get $big)) (local.set $__t5 (local.get $i)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8)))) (i64.and (local.get $product) (i64.const 4294967295)))
          (local.set $carry (i64.shr_u (local.get $product) (i64.const 32)))
        )
        (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
        (br $loop_1)
      )
    )
    (if (i64.ne (local.get $carry) (i64.const 0))
      (then
        (i64.store (block (result i32) (local.set $__t6 (local.get $big)) (local.set $__t7 (i32.add (local.get $used) (i32.const 1))) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 8)))) (local.get $carry))
        (i64.store (block (result i32) (local.set $__t8 (local.get $big)) (local.set $__t9 (i32.const 0)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 8)))) (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
      ))
  )
  (func $_bigSubtract (param $big i32) (param $other i32)
    (local $used i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $borrow i64)
    (local $i i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $owed i64)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local $__t6 i32)
    (local $__t7 i32)
    (local $__t8 i32)
    (local $__t9 i32)
    (local $__t10 i32)
    (local $__t11 i32)
    (local $__t12 i32)
    (local $__t13 i32)
    (local $__t14 i32)
    (local $__t15 i32)
    (local $__t16 i32)
    (local $__t17 i32)
    (local.set $used (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t0 (local.get $big)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8)))))))
    (local.set $borrow (i64.const 0))
    (local.set $__range_cursor_0 (i64.extend_i32_s (i32.const 1)))
    (local.set $__range_bound_0 (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
    (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
        (block $cont_1
          (local.set $owed (i64.add (i64.load (block (result i32) (local.set $__t2 (local.get $other)) (local.set $__t3 (local.get $i)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8))))) (local.get $borrow)))
          (if (i64.ge_u (i64.load (block (result i32) (local.set $__t4 (local.get $big)) (local.set $__t5 (local.get $i)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8))))) (local.get $owed))
            (then
              (i64.store (block (result i32) (local.set $__t6 (local.get $big)) (local.set $__t7 (local.get $i)) (if (i32.ge_u (local.get $__t7) (i32.load (local.get $__t6))) (then unreachable)) (i32.add (i32.add (local.get $__t6) (i32.const 4)) (i32.mul (local.get $__t7) (i32.const 8)))) (i64.sub (i64.load (block (result i32) (local.set $__t8 (local.get $big)) (local.set $__t9 (local.get $i)) (if (i32.ge_u (local.get $__t9) (i32.load (local.get $__t8))) (then unreachable)) (i32.add (i32.add (local.get $__t8) (i32.const 4)) (i32.mul (local.get $__t9) (i32.const 8))))) (local.get $owed)))
              (local.set $borrow (i64.const 0))
            )
            (else
              (i64.store (block (result i32) (local.set $__t10 (local.get $big)) (local.set $__t11 (local.get $i)) (if (i32.ge_u (local.get $__t11) (i32.load (local.get $__t10))) (then unreachable)) (i32.add (i32.add (local.get $__t10) (i32.const 4)) (i32.mul (local.get $__t11) (i32.const 8)))) (i64.add (i64.load (block (result i32) (local.set $__t12 (local.get $big)) (local.set $__t13 (local.get $i)) (if (i32.ge_u (local.get $__t13) (i32.load (local.get $__t12))) (then unreachable)) (i32.add (i32.add (local.get $__t12) (i32.const 4)) (i32.mul (local.get $__t13) (i32.const 8))))) (i64.sub (i64.const 4294967296) (local.get $owed))))
              (local.set $borrow (i64.const 1))
            ))
        )
        (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
        (br $loop_1)
      )
    )
    (block $brk_2
      (loop $loop_2
        (br_if $brk_2 (i32.eqz (if (result i32) (i32.gt_s (local.get $used) (i32.const 0)) (then (i64.eq (i64.load (block (result i32) (local.set $__t14 (local.get $big)) (local.set $__t15 (local.get $used)) (if (i32.ge_u (local.get $__t15) (i32.load (local.get $__t14))) (then unreachable)) (i32.add (i32.add (local.get $__t14) (i32.const 4)) (i32.mul (local.get $__t15) (i32.const 8))))) (i64.const 0))) (else (i32.const 0)))))
        (local.set $used (i32.sub (local.get $used) (i32.const 1)))
        (br $loop_2)
      )
    )
    (i64.store (block (result i32) (local.set $__t16 (local.get $big)) (local.set $__t17 (i32.const 0)) (if (i32.ge_u (local.get $__t17) (i32.load (local.get $__t16))) (then unreachable)) (i32.add (i32.add (local.get $__t16) (i32.const 4)) (i32.mul (local.get $__t17) (i32.const 8)))) (i64.extend_i32_s (local.get $used)))
  )
  (func $_bigSet (param $target i32) (param $source i32)
    (local $used i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $i i32)
    (local $__range_cursor_0 i64)
    (local $__range_bound_0 i64)
    (local $__range_step_0 i64)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local.set $used (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t0 (local.get $source)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8)))))))
    (drop (block (result i32) (call $_bigUse (local.get $target) (local.get $used)) (i32.const 0)))
    (local.set $__range_cursor_0 (i64.extend_i32_s (i32.const 1)))
    (local.set $__range_bound_0 (i64.extend_i32_s (i32.add (local.get $used) (i32.const 1))))
    (local.set $__range_step_0 (i64.extend_i32_s (i32.const 1)))
    (if (i64.le_s (local.get $__range_step_0) (i64.const 0)) (then unreachable))
    (block $brk_1
      (loop $loop_1
        (br_if $brk_1 (i32.eqz (block (result i32) (local.set $i (i32.wrap_i64 (local.get $__range_cursor_0))) (i64.lt_s (local.get $__range_cursor_0) (local.get $__range_bound_0)))))
        (block $cont_1
          (i64.store (block (result i32) (local.set $__t2 (local.get $target)) (local.set $__t3 (local.get $i)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8)))) (i64.load (block (result i32) (local.set $__t4 (local.get $source)) (local.set $__t5 (local.get $i)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8))))))
        )
        (local.set $__range_cursor_0 (i64.add (local.get $__range_cursor_0) (local.get $__range_step_0)))
        (br $loop_1)
      )
    )
  )
  (func $_bigUse (param $big i32) (param $used i32)
    (local $i i32)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local $__t5 i32)
    (local.set $i (i32.wrap_i64 (i64.load (block (result i32) (local.set $__t0 (local.get $big)) (local.set $__t1 (i32.const 0)) (if (i32.ge_u (local.get $__t1) (i32.load (local.get $__t0))) (then unreachable)) (i32.add (i32.add (local.get $__t0) (i32.const 4)) (i32.mul (local.get $__t1) (i32.const 8)))))))
    (block $brk_0
      (loop $loop_0
        (br_if $brk_0 (i32.eqz (i32.gt_s (local.get $i) (local.get $used))))
        (i64.store (block (result i32) (local.set $__t2 (local.get $big)) (local.set $__t3 (local.get $i)) (if (i32.ge_u (local.get $__t3) (i32.load (local.get $__t2))) (then unreachable)) (i32.add (i32.add (local.get $__t2) (i32.const 4)) (i32.mul (local.get $__t3) (i32.const 8)))) (i64.const 0))
        (local.set $i (i32.sub (local.get $i) (i32.const 1)))
        (br $loop_0)
      )
    )
    (i64.store (block (result i32) (local.set $__t4 (local.get $big)) (local.set $__t5 (i32.const 0)) (if (i32.ge_u (local.get $__t5) (i32.load (local.get $__t4))) (then unreachable)) (i32.add (i32.add (local.get $__t4) (i32.const 4)) (i32.mul (local.get $__t5) (i32.const 8)))) (i64.extend_i32_s (local.get $used)))
  )
  (func $__azora_drop_pack_0 (param $self i32) (local $i i32)
    (if (local.get $self) (then
      (call $__free (local.get $self))))
  )
  (func $__azora_drop_pack_1 (param $self i32) (local $i i32)
    (if (local.get $self) (then
      (call $__free (local.get $self))))
  )
  (func $__azora_drop_pack_2 (param $self i32) (local $i i32)
    (if (local.get $self) (then
      (call $__free (local.get $self))))
  )
  (data (i32.const 1024) "\03\00\00\00NaN")
  (data (i32.const 1032) "\09\00\00\00-Infinity")
  (data (i32.const 1048) "\08\00\00\00Infinity")
  (data (i32.const 1060) "\01\00\00\00E")
  (data (i32.const 1072) "\00\00\00\00\00\00\f0\3f\00\00\00\00\00\00\00\00\35\33\fb\a9\3d\16\f0\3f\b7\cd\b8\9a\29\61\9b\3c\61\80\77\3e\9a\2c\f0\3f\5d\08\5b\53\83\90\71\bc\85\7f\6e\e8\15\43\f0\3f\6e\c9\77\19\1c\a3\90\bc\74\85\15\d3\b0\59\f0\3f\65\b4\75\a4\e2\73\8d\3c\de\f6\dd\29\6b\70\f0\3f\27\3c\b1\e2\df\91\8c\bc\c8\9b\75\18\45\87\f0\3f\ff\84\b2\4b\be\86\61\3c\83\f3\c6\ca\3e\9e\f0\3f\36\61\31\18\78\48\91\3c\0f\89\f9\6c\58\b5\f0\3f\0b\61\dc\4a\2e\a6\98\3c\f7\47\72\2b\92\cc\f0\3f\71\4f\e2\16\dc\1e\90\3c\a2\d1\d3\32\ec\e3\f0\3f\53\7b\c5\27\17\3a\40\3c\1b\d3\fe\af\66\fb\f0\3f\7b\bd\4e\c4\ed\9b\6b\bc\51\5b\12\d0\01\13\f1\3f\3a\9b\44\39\10\c5\96\bc\cc\31\6c\c0\bd\2a\f1\3f\c7\a5\6c\b3\14\b5\51\bc\e0\2d\a9\ae\9a\42\f1\3f\9e\36\f1\9a\bf\2f\93\bc\51\8e\a5\c8\98\5a\f1\3f\0a\ab\ee\b9\6a\40\82\3c\7b\51\7d\3c\b8\72\f1\3f\76\8a\d7\b9\41\90\81\bc\ea\8d\8c\38\f9\8a\f1\3f\6c\0f\97\d1\23\10\91\bc\75\cb\6f\eb\5b\a3\f1\3f\e4\68\49\7b\4c\5b\8e\3c\d4\5c\04\84\e0\bb\f1\3f\07\f6\2e\35\86\53\99\bc\aa\b9\68\31\87\d4\f1\3f\3c\64\a2\00\6e\01\9e\3c\1d\d9\fc\22\50\ed\f1\3f\8c\b7\7b\02\98\df\91\bc\d6\8c\62\88\3b\06\f2\3f\95\84\4a\81\75\c7\8d\3c\96\dc\7d\91\49\1f\f2\3f\ee\a5\94\94\7e\a9\82\3c\38\62\75\6e\7a\38\f2\3f\73\05\c7\b6\7e\b0\99\3c\3f\a6\b2\4f\ce\51\f2\3f\a4\f4\f4\be\55\c1\8a\3c\dd\7c\e2\65\45\6b\f2\3f\d9\e9\40\99\33\bd\82\3c\81\63\f5\e1\df\84\f2\3f\7e\0d\3f\8c\3a\4c\9a\bc\e1\de\1f\f5\9d\9e\f2\3f\55\12\ad\af\e8\12\86\3c\90\d9\da\d0\7f\b8\f2\3f\a4\1a\38\d6\dc\0a\41\bc\0b\03\e4\a6\85\d2\f2\3f\d5\41\db\54\47\02\90\3c\56\2f\3e\a9\af\ec\f2\3f\83\23\d5\45\0f\ca\71\3c\15\b7\31\0a\fe\06\f3\3f\e4\82\31\d2\6a\f4\86\3c\31\d8\4c\fc\70\21\f3\3f\7c\04\18\8e\e7\9c\8a\3c\ff\16\64\b2\08\3c\f3\3f\a6\59\36\84\21\27\93\3c\f1\9f\92\5f\c5\56\f3\3f\28\46\4e\5c\ee\5c\8b\bc\cb\a9\3a\37\a7\71\f3\3f\e2\ea\42\bf\ea\3a\96\bc\66\d8\05\6d\ae\8c\f3\3f\bd\04\99\3c\8d\95\9e\bc\f7\9f\e5\34\db\a7\f3\3f\e3\f5\61\d6\36\e4\75\bc\e5\a8\13\c3\2d\c3\f3\3f\c3\29\5d\37\f8\ff\9e\bc\22\34\12\4c\a6\de\f3\3f\bc\9e\f0\11\09\da\8a\3c\1c\80\ac\04\45\fa\f3\3f\f3\f9\56\f9\23\d0\97\bc\2a\2e\f7\21\0a\16\f4\3f\78\92\30\1c\69\f3\5e\bc\97\a8\50\d9\f5\31\f4\3f\99\79\5f\e3\dd\c7\81\bc\2d\89\61\60\08\4e\f4\3f\d0\80\ef\04\7a\9b\48\3c\57\00\1d\ed\41\6a\f4\3f\76\8a\64\d1\4b\94\9c\3c\d0\3c\c1\b5\a2\86\f4\3f\f0\62\90\b6\a3\c1\73\3c\de\d3\d7\f0\2a\a3\f4\3f\56\be\d1\f3\62\cb\99\3c\27\2a\36\d5\da\bf\f4\3f\e2\42\ec\af\97\43\7d\3c\0d\dd\fd\99\b2\dc\f4\3f\33\78\6a\bc\db\ec\98\3c\a7\2c\9d\76\b2\f9\f4\3f\e3\57\59\d2\09\b3\94\bc\42\66\cf\a2\da\16\f5\3f\ef\93\bd\69\85\76\8f\bc\82\4f\9d\56\2b\34\f5\3f\ad\3c\b1\1d\be\7a\80\bc\0f\92\5d\ca\a4\51\f5\3f\9b\e5\ed\ef\9c\68\8d\bc\da\27\b5\36\47\6f\f5\3f\ad\93\1d\01\2c\bb\99\3c\fd\c7\97\d4\12\8d\f5\3f\e8\1d\9a\5b\e1\95\82\3c\29\54\48\dd\07\ab\f5\3f\ad\47\46\05\4c\32\96\3c\b7\46\59\8a\26\c9\f5\3f\a2\86\69\81\1b\4b\3c\3c\48\21\ad\15\6f\e7\f5\3f\5e\e6\80\30\f9\a6\9b\3c\09\dc\76\b9\e1\05\f6\3f\47\de\56\9b\42\e2\93\bc\85\55\3a\b0\7e\24\f6\3f\97\b4\40\7e\c1\83\93\bc\20\c3\cc\34\46\43\f6\3f\33\89\9d\75\3c\48\8c\bc\25\22\55\82\38\62\f6\3f\34\1c\59\87\09\b6\9b\bc\73\a9\4c\d4\55\81\f6\3f\65\3e\f7\44\ae\38\60\3c\cd\3b\7f\66\9e\a0\f6\3f\56\64\b2\13\34\dd\9b\bc\bf\da\0b\75\12\c0\f6\3f\0d\0b\ff\67\56\89\72\bc\2f\1a\65\3c\b2\df\f6\3f\ab\88\3c\68\3a\be\6b\bc\84\94\51\f9\7d\ff\f6\3f\f6\0e\86\25\0f\3c\88\bc\74\5f\ec\e8\75\1f\f7\3f\99\7a\88\86\47\6e\81\bc\74\81\a5\48\9a\3f\f7\3f\3c\d5\65\6c\d9\a8\90\bc\c9\67\42\56\eb\5f\f7\3f\d3\6d\31\57\59\24\90\bc\3f\5d\de\4f\69\80\f7\3f\2d\16\02\0a\b8\66\98\3c\87\01\eb\73\14\a1\f7\3f\2f\99\04\ee\77\15\84\bc\32\c1\30\01\ed\c1\f7\3f\d6\4d\16\d1\4c\12\9f\3c\62\4e\cf\36\f3\e2\f7\3f\7e\79\15\ba\02\5d\70\3c\12\1a\3e\54\27\04\f8\3f\2b\97\6d\62\86\7c\92\bc\13\ce\4c\99\89\25\f8\3f\d8\32\15\d4\1d\4c\9d\bc\ad\c7\23\46\1a\47\f8\3f\fb\cd\41\a3\84\d6\88\bc\ed\92\44\9b\d9\68\f8\3f\ba\f6\d4\9b\f8\c6\9f\bc\99\66\8a\d9\c7\8a\f8\3f\3a\b5\7c\f3\c2\94\99\3c\db\a0\2a\42\e5\ac\f8\3f\27\4b\86\56\f1\e9\96\3c\8c\44\b5\16\32\cf\f8\3f\aa\e3\e9\32\5e\d5\70\bc\36\77\15\99\ae\f1\f8\3f\6c\97\e3\a2\13\cc\85\3c\c6\ff\91\0b\5b\14\f9\3f\24\25\58\2e\79\d6\9d\bc\e5\c5\cd\b0\37\37\f9\3f\bc\7e\b5\81\c7\5f\67\bc\0f\52\c8\cb\44\5a\f9\3f\39\f0\a5\96\7c\4b\76\bc\50\4e\de\9f\82\7d\f9\3f\d1\85\1b\7c\5b\18\9d\bc\ba\07\ca\70\f1\a0\f9\3f\32\e6\ce\91\bd\73\91\bc\90\f0\a3\82\91\c4\f9\3f\be\f2\71\b0\46\7c\7c\3c\23\23\e3\19\63\e8\f9\3f\6e\4c\e6\78\ca\24\78\3c\65\e5\5d\7b\66\0c\fa\3f\33\d5\1c\5d\49\59\93\bc\33\2d\4a\ec\9b\30\fa\3f\ab\36\dc\7d\5c\30\96\3c\5d\25\3e\b2\03\55\fa\3f\e1\41\8d\db\6e\2f\9d\bc\58\b3\30\13\9e\79\fa\3f\c7\63\c5\ca\7e\cb\9b\3c\bf\fd\79\55\6b\9e\fa\3f\31\fd\f7\0e\c9\fa\90\3c\7a\f3\d3\bf\6b\c3\fa\3f\d0\6c\e7\ca\34\92\8f\bc\ad\d3\5a\99\9f\e8\fa\3f\81\cc\5d\34\cd\a1\97\3c\66\b6\8d\29\07\0e\fb\3f\25\e4\80\4c\f5\de\9b\bc\fb\15\4f\b8\a2\33\fb\3f\08\d7\84\30\5e\80\62\bc\3a\59\e5\8d\72\59\fb\3f\e3\6d\ba\bb\df\71\9c\bc\47\5e\fb\f2\76\7f\fb\3f\3b\ac\54\7e\4f\58\75\bc\4a\06\a1\30\b0\a5\fb\3f\2e\29\54\0e\d3\fc\9e\bc\d2\c1\4b\90\1e\cc\fb\3f\84\9e\2d\7a\d0\3d\82\3c\09\1e\d7\5b\c2\f2\fb\3f\73\9c\6b\3f\ca\fd\9e\bc\9c\52\85\dd\9b\19\fc\3f\dd\48\50\89\65\10\81\3c\7a\d0\ff\5f\ab\40\fc\3f\0a\c6\83\e0\37\45\9b\3c\4b\d1\57\2e\f1\67\fc\3f\ad\3c\48\ff\4d\88\92\3c\b5\e7\06\94\6d\8f\fc\3f\44\5c\80\48\bc\ac\71\3c\69\90\ef\dc\20\b7\fc\3f\db\49\e9\d1\cb\03\75\3c\fa\c3\5d\55\0b\df\fc\3f\72\9d\82\53\3b\d8\8d\bc\7c\89\07\4a\2d\07\fd\3f\9c\7a\79\43\37\bc\9c\bc\f2\89\0d\08\87\2f\fd\3f\78\85\9d\71\7b\48\9d\bc\87\a4\fb\dc\18\58\fd\3f\07\37\5b\d7\02\ed\82\3c\98\83\c9\16\e3\80\fd\3f\e8\df\ed\8b\c1\1e\91\bc\85\32\db\03\e6\a9\fd\3f\32\b5\6d\69\00\23\9c\3c\60\b4\01\f3\21\d3\fd\3f\c3\18\f0\78\57\da\92\3c\5f\9b\7b\33\97\fc\fd\3f\5c\4b\18\4f\cd\a5\91\bc\29\a1\f5\14\46\26\fe\3f\96\14\7a\81\27\b6\97\bc\f6\3f\8b\e7\2e\50\fe\3f\8f\cc\a9\80\89\9e\83\3c\83\4c\c7\fb\51\7a\fe\3f\e2\8d\0c\ca\22\d5\92\3c\da\90\a4\a2\af\a4\fe\3f\93\28\9c\17\23\9c\9e\bc\f1\67\8e\2d\48\cf\fe\3f\8c\ad\11\b4\f3\93\9c\bc\27\5a\61\ee\1b\fa\fe\3f\b0\b6\a4\86\f4\c7\9d\3c\97\ba\6b\37\2b\25\ff\3f\43\8e\0d\bf\a5\a1\93\3c\40\45\6e\5b\76\50\ff\3f\8b\a1\d8\2d\e1\d3\99\3c\14\be\9c\ad\fd\7b\ff\3f\0a\35\06\d0\12\bb\9d\bc\d8\90\9e\81\c1\a7\ff\3f\1e\93\a5\f3\53\48\87\3c\f1\71\8f\2b\c2\d3\ff\3f\e7\79\65\96\74\eb\62\3c\00\00\00\00\00\00\f0\3f\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\a0\ef\3f\aa\a2\88\a3\48\24\88\3f\a0\09\7f\13\16\4b\10\3c\00\00\00\00\00\60\ef\3f\c1\0c\98\25\a9\32\94\3f\92\41\00\39\af\cd\38\bc\00\00\00\00\00\28\ef\3f\e6\18\b7\58\c2\5c\9b\3f\65\19\e8\bf\af\b8\11\3c\00\00\00\00\00\e8\ee\3f\3a\35\bc\62\5a\ce\a1\3f\1c\b6\33\03\39\39\4c\bc\00\00\00\00\00\b0\ee\3f\ef\ce\03\4c\5c\71\a5\3f\56\1b\50\ec\88\bf\2b\bc\00\00\00\00\00\78\ee\3f\14\73\fd\3e\07\1b\a9\3f\bf\27\b5\9a\44\60\2d\3c\00\00\00\00\00\38\ee\3f\6f\d8\05\64\ed\52\ad\3f\c0\c8\14\22\eb\6a\41\3c\00\00\00\00\00\00\ee\3f\07\3a\9e\b5\98\85\b0\3f\32\bf\02\99\00\d7\5d\bc\00\00\00\00\00\c8\ed\3f\69\c3\d8\c3\36\65\b2\3f\f0\16\dd\e2\4b\60\5d\3c\00\00\00\00\00\90\ed\3f\ad\df\db\03\5e\48\b4\3f\6e\bc\ad\9a\34\ba\51\3c\00\00\00\00\00\60\ed\3f\cb\91\97\4d\5a\e9\b5\3f\0a\45\5c\5c\74\38\5f\3c\00\00\00\00\00\28\ed\3f\c9\93\c2\87\36\d3\b7\3f\75\70\3e\e6\63\f0\5c\bc\00\00\00\00\00\f0\ec\3f\48\25\4d\2d\c3\c0\b9\3f\32\15\cc\3c\be\b0\4f\3c\00\00\00\00\00\c0\ec\3f\1c\5b\ad\8d\c8\6a\bb\3f\9f\a5\1c\ed\7e\05\40\bc\00\00\00\00\00\88\ec\3f\e2\10\92\65\55\5f\bd\3f\fb\a8\34\2a\0c\e6\4c\3c\00\00\00\00\00\58\ec\3f\e3\92\d9\cd\70\0f\bf\3f\71\ca\1d\2c\27\6c\3f\3c\00\00\00\00\00\28\ec\3f\18\4b\4d\35\35\61\c0\3f\97\53\ba\03\0d\8a\51\3c\00\00\00\00\00\f8\eb\3f\c3\98\c3\05\26\3c\c1\3f\88\8b\50\f6\94\dd\6f\bc\00\00\00\00\00\c8\eb\3f\63\72\80\d9\8f\18\c2\3f\8f\26\01\c7\50\7f\3e\bc\00\00\00\00\00\98\eb\3f\96\0a\bc\cb\77\f6\c2\3f\27\55\7e\e1\d3\fb\69\bc\00\00\00\00\00\68\eb\3f\7f\c2\6b\12\e3\d5\c3\3f\aa\58\62\4b\28\7c\69\3c\00\00\00\00\00\38\eb\3f\a4\22\fe\fe\d6\b6\c4\3f\5e\8d\ca\73\ab\67\67\3c\00\00\00\00\00\08\eb\3f\f1\52\1d\ff\58\99\c5\3f\87\5a\bf\c6\12\4d\6f\3c\00\00\00\00\00\d8\ea\3f\71\57\78\9d\6e\7d\c6\3f\b8\5f\da\e0\14\06\61\bc\00\00\00\00\00\b0\ea\3f\4d\d1\4f\07\b9\3c\c7\3f\01\cf\b4\00\a0\21\65\bc\00\00\00\00\00\80\ea\3f\c2\a3\51\65\c1\23\c8\3f\81\e7\0b\e7\2c\23\61\bc\00\00\00\00\00\58\ea\3f\bf\2d\ac\eb\88\e5\c8\3f\12\ff\d7\5d\9a\6a\64\bc\00\00\00\00\00\30\ea\3f\38\aa\eb\8d\77\a8\c9\3f\7f\f8\71\d8\df\47\6f\3c\00\00\00\00\00\00\ea\3f\e3\d9\8a\3c\ed\93\ca\3f\03\72\e9\9d\fa\ca\6b\3c\00\00\00\00\00\d8\e9\3f\db\ac\13\a2\71\59\cb\3f\8f\2f\c4\ad\8a\2f\6e\bc\00\00\00\00\00\b0\e9\3f\b4\f9\17\ab\28\20\cc\3f\f1\a5\53\38\aa\11\6f\3c\00\00\00\00\00\88\e9\3f\88\19\7f\15\16\e8\cc\3f\b0\97\a2\32\41\74\55\bc\00\00\00\00\00\60\e9\3f\40\89\d4\b0\3d\b1\cd\3f\b9\6c\f9\49\1d\a1\5a\3c\00\00\00\00\00\38\e9\3f\2a\7e\b7\5e\a3\7b\ce\3f\64\75\9b\6c\c8\1d\41\3c\00\00\00\00\00\10\e9\3f\29\f2\4d\13\4b\47\cf\3f\ad\6a\d7\de\77\7c\52\bc\00\00\00\00\00\e8\e8\3f\73\a4\dd\6a\1c\0a\d0\3f\8a\7a\e1\b9\88\d6\78\3c\00\00\00\00\00\c0\e8\3f\62\58\4d\60\38\71\d0\3f\38\91\4e\ed\16\db\7c\3c\00\00\00\00\00\98\e8\3f\ef\b1\3e\81\fb\d8\d0\3f\d5\2b\17\b0\e2\dd\7c\bc\00\00\00\00\00\78\e8\3f\3b\71\00\cd\77\2c\d1\3f\26\ba\bc\8f\50\a4\64\3c\00\00\00\00\00\50\e8\3f\fa\c2\9b\3b\6d\95\d1\3f\5d\a1\50\8d\d6\b9\77\3c\00\00\00\00\00\28\e8\3f\a7\47\cf\e7\0f\ff\d1\3f\50\14\0c\ff\13\b5\75\3c\00\00\00\00\00\08\e8\3f\c7\56\4e\49\10\54\d2\3f\2a\25\7f\f7\0e\ac\77\3c\00\00\00\00\00\e0\e7\3f\54\93\dc\7c\f0\be\d2\3f\88\60\d8\7f\ad\2d\78\bc\00\00\00\00\00\c0\e7\3f\e4\5c\d3\e1\f1\14\d3\3f\dc\c3\e5\09\99\d6\73\bc\00\00\00\00\00\98\e7\3f\b2\4c\56\28\17\81\d3\3f\36\b2\02\07\3a\49\6e\bc\00\00\00\00\00\78\e7\3f\ba\6d\94\b5\1f\d8\d3\3f\6d\e3\42\16\ab\1e\7c\3c\00\00\00\00\00\58\e7\3f\42\26\f6\3f\9f\2f\d4\3f\ae\bb\ca\2c\08\bf\7b\bc\00\00\00\00\00\38\e7\3f\70\87\95\0e\97\87\d4\3f\c6\f4\25\cf\65\84\7b\3c\00\00\00\00\00\10\e7\3f\10\98\ba\eb\37\f6\d4\3f\45\92\4b\12\b3\8c\75\bc\00\00\00\00\00\f0\e6\3f\a9\e1\7b\1b\43\4f\d5\3f\14\b9\da\bb\fd\ac\7a\bc\00\00\00\00\00\d0\e6\3f\a1\df\be\db\ca\a8\d5\3f\37\e0\b3\df\2b\6c\5e\bc\00\00\00\00\00\b0\e6\3f\ec\91\f0\8a\d0\02\d6\3f\3f\b7\09\0c\92\e8\56\bc\00\00\00\00\00\90\e6\3f\0b\e0\4c\8d\55\5d\d6\3f\0a\48\48\47\5a\60\77\bc\00\00\00\00\00\70\e6\3f\fd\a3\ff\4c\5b\b8\d6\3f\08\cb\af\8d\2c\af\68\bc\00\00\00\00\00\50\e6\3f\7c\a1\46\3a\e3\13\d7\3f\d3\38\ae\05\7a\36\79\bc\00\00\00\00\00\30\e6\3f\75\71\94\cb\ee\6f\d7\3f\62\a3\4e\eb\d9\18\71\bc\00\00\00\00\00\18\e6\3f\47\7a\07\c1\4e\b5\d7\3f\c0\b9\1e\f8\28\4a\3f\bc\00\00\00\00\00\f8\e5\3f\63\af\90\49\44\12\d8\3f\12\8b\9e\50\66\4a\5f\bc\00\00\00\00\00\d8\e5\3f\8e\14\05\9d\c1\6f\d8\3f\ff\9e\99\bd\ed\c8\7f\3c\00\00\00\00\00\b8\e5\3f\be\a0\65\4a\c8\cd\d8\3f\b1\82\2b\af\95\5a\71\bc\00\00\00\00\00\a0\e5\3f\8a\f6\5b\63\a8\14\d9\3f\c5\f2\c1\98\bb\d4\7a\bc\00\00\00\00\00\80\e5\3f\ae\56\13\43\a3\73\d9\3f\8f\83\cf\16\28\9d\68\bc\00\00\00\00\00\60\e5\3f\3b\ed\15\ea\2b\d3\d9\3f\87\e1\d3\cf\cb\7b\48\3c\00\00\00\00\00\48\f5\3f\04\14\fd\8b\55\41\d2\bf\2d\87\5c\6a\e0\ba\e9\3b\00\00\00\00\00\28\f5\3f\be\16\37\c3\d0\e0\d1\bf\61\fe\93\1a\36\55\6e\bc\00\00\00\00\00\10\f5\3f\6f\23\d4\2d\0d\98\d1\bf\47\d1\e4\b0\d1\d3\79\bc\00\00\00\00\00\f0\f4\3f\b0\a8\93\02\87\36\d1\bf\4a\d2\ed\98\62\b6\77\bc\00\00\00\00\00\d8\f4\3f\a4\7d\65\5f\00\ed\d0\bf\2a\e8\bf\2a\bd\56\7c\bc\00\00\00\00\00\c0\f4\3f\e3\90\73\e2\24\a3\d0\bf\03\1c\06\e8\fd\dc\77\bc\00\00\00\00\00\a0\f4\3f\41\d0\b4\94\25\40\d0\bf\2d\02\a5\17\c2\8e\62\3c\00\00\00\00\00\88\f4\3f\cc\07\e6\33\02\eb\cf\bf\7f\70\8c\5e\2d\e3\66\bc\00\00\00\00\00\70\f4\3f\37\7b\4b\56\0a\55\cf\bf\37\8c\01\fd\6d\5f\2c\bc\00\00\00\00\00\50\f4\3f\60\5a\aa\52\02\8c\ce\bf\9b\c8\bf\39\3a\e0\46\3c\00\00\00\00\00\38\f4\3f\2f\2d\72\0c\6c\f4\cd\bf\e7\22\07\f2\16\56\60\bc\00\00\00\00\00\20\f4\3f\91\bb\4f\6b\21\5c\cd\bf\40\4d\7e\59\43\e4\66\bc\00\00\00\00\00\08\f4\3f\02\65\17\c0\20\c3\cc\bf\85\3a\79\53\a6\39\60\bc\00\00\00\00\00\f0\f3\3f\c1\18\8c\55\68\29\cc\bf\6b\fb\a3\38\ee\3d\67\3c\00\00\00\00\00\d8\f3\3f\3b\0c\42\70\f6\8e\cb\bf\88\fe\e3\0e\bd\99\69\3c\00\00\00\00\00\c0\f3\3f\f3\bf\80\4e\c9\f3\ca\bf\85\19\64\f3\cf\98\53\3c\00\00\00\00\00\a8\f3\3f\cd\4d\24\28\df\57\ca\bf\39\4e\a2\32\f1\9a\4b\3c\00\00\00\00\00\90\f3\3f\83\fb\7d\2e\36\bb\c9\bf\0c\3e\00\1f\e3\75\65\bc\00\00\00\00\00\78\f3\3f\de\0b\34\8c\cc\1d\c9\bf\82\71\d1\bf\77\af\5a\bc\00\00\00\00\00\60\f3\3f\11\c9\20\65\a0\7f\c8\bf\9a\8d\a0\bf\fd\f7\6b\3c\00\00\00\00\00\48\f3\3f\74\c2\30\d6\af\e0\c7\bf\73\c3\fc\0e\27\3e\58\3c\00\00\00\00\00\30\f3\3f\a5\37\40\f5\f8\40\c7\bf\db\4c\a8\62\40\26\5b\3c\00\00\00\00\00\18\f3\3f\d2\aa\f7\d0\79\a0\c6\bf\18\7f\2a\ac\cb\ed\1e\3c\00\00\00\00\00\00\f3\3f\d4\93\a7\70\30\ff\c5\bf\6e\6f\fc\fa\0e\c6\5b\3c\00\00\00\00\00\e8\f2\3f\6f\2d\23\d4\1a\5d\c5\bf\39\08\06\6e\96\c8\5a\3c\00\00\00\00\00\d8\f2\3f\b2\30\a2\f4\99\f0\c4\bf\94\47\b2\a1\02\0a\2a\bc\00\00\00\00\00\c0\f2\3f\1e\7d\cb\6c\2b\4d\c4\bf\88\1f\3e\54\f6\f4\69\bc\00\00\00\00\00\a8\f2\3f\76\a3\31\2d\eb\a8\c3\bf\f4\98\f0\ab\a8\20\32\3c\00\00\00\00\00\90\f2\3f\d3\7f\e4\18\d7\03\c3\bf\fa\91\60\d9\c7\b9\06\3c\00\00\00\00\00\80\f2\3f\23\f5\1f\f8\52\95\c2\bf\bf\7d\40\1c\77\01\63\bc\00\00\00\00\00\68\f2\3f\c3\c2\2d\0e\d9\ee\c1\bf\40\85\db\44\7b\e4\64\3c\00\00\00\00\00\50\f2\3f\ac\42\67\84\85\47\c1\bf\07\7f\3a\3e\81\28\6a\bc\00\00\00\00\00\40\f2\3f\59\8e\d0\7c\7e\d7\c0\bf\ac\30\90\5e\dc\a5\69\bc\00\00\00\00\00\28\f2\3f\4b\3d\bf\42\bb\2e\c0\bf\c6\92\cb\01\9c\4b\4f\3c\00\00\00\00\00\18\f2\3f\df\7d\c3\fe\79\7b\bf\bf\83\17\d0\7e\89\7e\48\3c\00\00\00\00\00\00\f2\3f\e6\f2\2a\6e\07\27\be\bf\62\01\1e\00\78\15\36\3c\00\00\00\00\00\f0\f1\3f\5d\b3\6c\d6\13\43\bd\bf\fa\90\1d\95\dd\90\57\bc\00\00\00\00\00\d8\f1\3f\65\67\14\18\a8\eb\bb\bf\30\a1\d5\c7\b7\2d\5e\3c\00\00\00\00\00\c8\f1\3f\fe\43\ee\9b\b4\05\bb\bf\98\f2\52\c2\c7\60\51\bc\00\00\00\00\00\b0\f1\3f\ad\33\20\46\42\ab\b9\bf\8e\4e\18\1c\9e\09\42\3c\00\00\00\00\00\a0\f1\3f\21\9b\31\d6\45\c3\b8\bf\a9\24\34\ab\97\a6\24\3c\00\00\00\00\00\88\f1\3f\13\be\a6\23\bf\65\b7\bf\2f\59\6a\ef\28\ff\50\bc\00\00\00\00\00\78\f1\3f\fc\c0\6e\72\b0\7b\b6\bf\ec\db\4d\21\2c\69\5b\3c\00\00\00\00\00\68\f1\3f\28\1c\f0\fd\ca\90\b5\bf\d2\76\ea\aa\c8\d5\53\bc\00\00\00\00\00\50\f1\3f\f0\46\a6\be\dc\2e\b4\bf\c9\96\59\93\4f\dd\4d\bc\00\00\00\00\00\40\f1\3f\d1\d1\1b\96\d7\41\b3\bf\bb\ec\7b\22\9f\59\5b\3c\00\00\00\00\00\30\f1\3f\17\14\0a\2f\f6\53\b2\bf\fd\4c\fc\63\59\12\1c\3c\00\00\00\00\00\18\f1\3f\fe\26\55\9b\83\ed\b0\bf\68\8a\98\a8\6e\25\27\bc\00\00\00\00\00\08\f1\3f\03\93\9b\11\e9\fa\af\bf\46\c4\a9\62\31\a1\3b\bc\00\00\00\00\00\f8\f0\3f\16\60\27\0c\07\19\ae\bf\c1\7d\a1\a7\18\99\41\3c\00\00\00\00\00\e8\f0\3f\2d\1f\92\d0\5d\35\ac\bf\a7\e3\3b\3e\a0\b2\39\3c\00\00\00\00\00\d0\f0\3f\eb\e3\c8\0e\83\5c\a9\bf\f2\0b\52\80\0e\5a\4f\bc\00\00\00\00\00\c0\f0\3f\fc\dc\32\f6\58\74\a7\bf\96\92\7b\a8\3c\8d\41\bc\00\00\00\00\00\b0\f0\3f\d5\e4\c8\af\5b\8a\a5\bf\72\2b\4e\2b\5c\e5\4c\3c\00\00\00\00\00\a0\f0\3f\60\bd\fe\b9\87\9e\a3\bf\bb\51\f5\37\a9\bf\45\3c\00\00\00\00\00\90\f0\3f\80\d9\23\89\d9\b0\a1\bf\81\c4\ba\89\e8\9a\3e\3c\00\00\00\00\00\78\f0\3f\c4\3c\54\6c\a6\91\9d\bf\ab\da\cb\08\e6\34\1d\3c\00\00\00\00\00\68\f0\3f\14\c5\1c\55\e7\ac\99\bf\7f\16\f8\1d\9c\40\33\bc\00\00\00\00\00\58\f0\3f\89\d3\b8\51\5a\c4\95\bf\b4\21\ec\c3\b6\10\3b\3c\00\00\00\00\00\48\f0\3f\e7\eb\9e\eb\f7\d7\91\bf\f9\db\d2\63\fe\41\2d\3c\00\00\00\00\00\38\f0\3f\4c\38\74\2c\71\cf\8b\bf\9a\49\8f\68\42\68\1f\3c\00\00\00\00\00\28\f0\3f\d9\a7\25\5d\29\e7\83\bf\06\3a\44\11\9a\f2\ef\3b\00\00\00\00\00\18\f0\3f\94\2e\d8\eb\11\ee\77\bf\90\5d\fc\e2\96\1e\16\3c\00\00\00\00\00\00\f0\3f\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00")
  (export "main" (func $main))
  (export "_doubleText" (func $_doubleText))
  (export "_floatText" (func $_floatText))
  (export "_specialText" (func $_specialText))
  (export "_decimalLayout" (func $_decimalLayout))
  (export "_realText" (func $_realText))
  (export "_charsText" (func $_charsText))
  (export "_bigOf" (func $_bigOf))
  (export "_bigShift" (func $_bigShift))
  (export "_bigMultiplyByPowerOf10" (func $_bigMultiplyByPowerOf10))
  (export "_bigSum" (func $_bigSum))
  (export "_bigCompare" (func $_bigCompare))
  (export "_bigMultiply" (func $_bigMultiply))
  (export "_bigSubtract" (func $_bigSubtract))
  (export "_bigSet" (func $_bigSet))
  (export "_bigUse" (func $_bigUse))
)