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
  (func $atan (param $a0 f64) (result f64)
    (call $rm.atan (local.get $a0))
  )
  (func $asin (param $a0 f64) (result f64)
    (call $rm.asin (local.get $a0))
  )
  (func $acos (param $a0 f64) (result f64)
    (call $rm.acos (local.get $a0))
  )
  (func $atan2 (param $a0 f64) (param $a1 f64) (result f64)
    (call $rm.atan2 (local.get $a0) (local.get $a1))
  )
  (func $hypot (param $a0 f64) (param $a1 f64) (result f64)
    (call $rm.hypot (local.get $a0) (local.get $a1))
  )
  (memory (export "memory") 16)
  (global $__free_lists i32 (i32.const 2256))
  (global $__heap (mut i32) (i32.const 2384))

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
  (func $rm.ddDiv (param $ah f64) (param $al f64) (param $bh f64) (param $bl f64) (result f64 f64)
    (local $q f64)
    (local $ph f64)
    (local $pl f64)
    local.get $ah
    local.get $bh
    f64.div
    local.set $q
    local.get $bh
    local.get $bl
    local.get $q
    call $rm.ddMulD
    local.set $pl
    local.set $ph
    local.get $q
    local.get $ah
    local.get $ph
    f64.sub
    local.get $pl
    f64.sub
    local.get $al
    f64.add
    local.get $bh
    f64.div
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
  (func $rm.atanFast (param $ah f64) (param $al f64) (result f64 f64)
    (local $kd f64)
    (local $k i64)
    (local $c f64)
    (local $nh f64)
    (local $nl f64)
    (local $ph f64)
    (local $pl f64)
    (local $dh f64)
    (local $dl f64)
    (local $th f64)
    (local $qh f64)
    (local $ql f64)
    (local $tl f64)
    (local $z f64)
    (local $p f64)
    (local $uh f64)
    (local $ul f64)
    local.get $ah
    f64.const 64
    f64.mul
    call $rm.nearest
    local.set $kd
    local.get $kd
    i64.trunc_f64_s
    local.set $k
    local.get $kd
    f64.const 0.015625
    f64.mul
    local.set $c
    local.get $ah
    local.get $c
    f64.sub
    local.get $al
    call $rm.twoSum
    local.set $nl
    local.set $nh
    local.get $ah
    local.get $c
    call $rm.twoProd
    local.set $pl
    local.set $ph
    f64.const 1
    local.get $ph
    call $rm.fastTwoSum
    local.set $dl
    local.set $dh
    local.get $dl
    local.get $pl
    local.get $al
    local.get $c
    f64.mul
    f64.add
    f64.add
    local.set $dl
    local.get $nh
    local.get $dh
    f64.div
    local.set $th
    local.get $th
    local.get $dh
    call $rm.twoProd
    local.set $ql
    local.set $qh
    local.get $nh
    local.get $qh
    f64.sub
    local.get $ql
    f64.sub
    local.get $nl
    f64.add
    local.get $th
    local.get $dl
    f64.mul
    f64.sub
    local.get $dh
    f64.div
    local.set $tl
    local.get $th
    local.get $th
    f64.mul
    local.set $z
    local.get $th
    local.get $z
    f64.mul
    f64.const -0.3333333333333333
    local.get $z
    f64.const 0.2
    local.get $z
    f64.const -0.14285714285714285
    local.get $z
    f64.const 0.1111111111111111
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    f64.add
    f64.mul
    local.set $p
    i64.const 2
    local.get $k
    i64.mul
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=1072
    local.get $th
    call $rm.twoSum
    local.set $ul
    local.set $uh
    local.get $uh
    local.get $ul
    i64.const 2
    local.get $k
    i64.mul
    i64.const 1
    i64.add
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=1072
    f64.add
    local.get $tl
    f64.add
    local.get $p
    f64.add
    return
    unreachable
  )
  (func $rm.atanExact (param $ah f64) (param $al f64) (result f64 f64)
    (local $kd f64)
    (local $k i64)
    (local $c f64)
    (local $nh f64)
    (local $nl f64)
    (local $dh f64)
    (local $dl f64)
    (local $th f64)
    (local $tl f64)
    (local $zh f64)
    (local $zl f64)
    (local $s f64)
    (local $ah2 f64)
    (local $al2 f64)
    (local $vh f64)
    (local $vl f64)
    (local $wh f64)
    (local $wl f64)
    local.get $ah
    f64.const 8
    f64.mul
    call $rm.nearest
    local.set $kd
    local.get $kd
    i64.trunc_f64_s
    local.set $k
    local.get $kd
    f64.const 0.125
    f64.mul
    local.set $c
    local.get $ah
    local.get $c
    f64.neg
    call $rm.twoSum
    local.set $nl
    local.set $nh
    local.get $nh
    local.get $nl
    local.get $al
    f64.add
    call $rm.fastTwoSum
    local.set $nl
    local.set $nh
    local.get $ah
    local.get $al
    local.get $c
    call $rm.ddMulD
    f64.const 1
    f64.const 0
    call $rm.ddAdd
    local.set $dl
    local.set $dh
    local.get $nh
    local.get $nl
    local.get $dh
    local.get $dl
    call $rm.ddDiv
    local.set $tl
    local.set $th
    local.get $th
    local.get $tl
    local.get $th
    local.get $tl
    call $rm.ddMul
    local.set $zl
    local.set $zh
    f64.const 0.04
    local.get $zh
    f64.mul
    f64.const 0.043478260869565216
    f64.sub
    local.get $zh
    f64.mul
    f64.const 0.047619047619047616
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.05263157894736842
    f64.sub
    local.get $zh
    f64.mul
    f64.const 0.058823529411764705
    f64.add
    local.get $zh
    f64.mul
    f64.const 0.06666666666666667
    f64.sub
    local.set $s
    local.get $s
    f64.const 0
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.07692307692307693
    f64.const -4.270088556250602e-18
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const -0.09090909090909091
    f64.const 2.523234146875356e-18
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.1111111111111111
    f64.const 6.1679056923619804e-18
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const -0.14285714285714285
    f64.const -7.93016446160826e-18
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const 0.2
    f64.const -1.1102230246251566e-17
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    f64.const -0.3333333333333333
    f64.const -1.850371707708594e-17
    call $rm.ddAdd
    local.set $al2
    local.set $ah2
    local.get $ah2
    local.get $al2
    local.get $zh
    local.get $zl
    call $rm.ddMul
    local.get $th
    local.get $tl
    call $rm.ddMul
    local.set $vl
    local.set $vh
    local.get $th
    local.get $tl
    local.get $vh
    local.get $vl
    call $rm.ddAdd
    local.set $wl
    local.set $wh
    local.get $wh
    local.get $wl
    i64.const 2
    local.get $k
    i64.mul
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=2112
    i64.const 2
    local.get $k
    i64.mul
    i64.const 1
    i64.add
    i32.wrap_i64
    i32.const 3
    i32.shl
    f64.load offset=2112
    call $rm.ddAdd
    return
    unreachable
  )
  (func $rm.atanQuadrant (param $ah f64) (param $al f64) (param $swap i32) (param $xneg i32) (result f64 f64)
    (local $h f64)
    (local $l f64)
    local.get $ah
    local.set $h
    local.get $al
    local.set $l
    local.get $swap
    if
    f64.const 1.5707963267948966
    f64.const 6.123233995736766e-17
    local.get $h
    f64.neg
    local.get $l
    f64.neg
    call $rm.ddAdd
    local.set $l
    local.set $h
    end
    local.get $xneg
    if
    f64.const 3.141592653589793
    f64.const 1.2246467991473532e-16
    local.get $h
    f64.neg
    local.get $l
    f64.neg
    call $rm.ddAdd
    local.set $l
    local.set $h
    end
    local.get $h
    local.get $l
    return
    unreachable
  )
  (func $rm.atan2Finite (param $ay f64) (param $ax f64) (param $xneg i32) (result f64)
    (local $swap i32)
    (local $num f64)
    (local $den f64)
    (local $nb i64)
    (local $db i64)
    (local $ns i64)
    (local $ds i64)
    (local $nm f64)
    (local $dm f64)
    (local $shift i64)
    (local $qh f64)
    (local $ph f64)
    (local $pl f64)
    (local $ql f64)
    (local $clamped i64)
    (local $unit f64)
    (local $cube f64)
    (local $r f64)
    (local $vh f64)
    (local $vl f64)
    (local $h f64)
    (local $l f64)
    (local $ah f64)
    (local $al f64)
    (local $fh f64)
    (local $fl f64)
    (local $gh f64)
    (local $gl f64)
    (local $ok i32)
    (local $out f64)
    (local $eh f64)
    (local $el f64)
    local.get $ay
    local.get $ax
    f64.gt
    local.set $swap
    local.get $ax
    local.get $ay
    local.get $swap
    select
    local.set $num
    local.get $ay
    local.get $ax
    local.get $swap
    select
    local.set $den
    local.get $num
    i64.reinterpret_f64
    local.set $nb
    local.get $den
    i64.reinterpret_f64
    local.set $db
    i64.const 0
    local.set $ns
    i64.const 0
    local.set $ds
    local.get $num
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $num
    f64.const 18014398509481984
    f64.mul
    i64.reinterpret_f64
    local.set $nb
    i64.const -54
    local.set $ns
    end
    local.get $den
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $den
    f64.const 18014398509481984
    f64.mul
    i64.reinterpret_f64
    local.set $db
    i64.const -54
    local.set $ds
    end
    local.get $nb
    i64.const 4503599627370495
    i64.and
    i64.const 4607182418800017408
    i64.or
    f64.reinterpret_i64
    local.set $nm
    local.get $db
    i64.const 4503599627370495
    i64.and
    i64.const 4607182418800017408
    i64.or
    f64.reinterpret_i64
    local.set $dm
    local.get $nb
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    local.get $ns
    i64.add
    local.get $db
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    local.get $ds
    i64.add
    i64.sub
    local.set $shift
    local.get $nm
    local.get $dm
    f64.div
    local.set $qh
    local.get $qh
    local.get $dm
    call $rm.twoProd
    local.set $pl
    local.set $ph
    local.get $nm
    local.get $ph
    f64.sub
    local.get $pl
    f64.sub
    local.get $dm
    f64.div
    local.set $ql
    local.get $shift
    i64.const -28
    i64.lt_s
    if
    local.get $shift
    local.set $clamped
    local.get $clamped
    i64.const -1000
    i64.lt_s
    if
    i64.const -1000
    local.set $clamped
    end
    local.get $clamped
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    local.set $unit
    f64.const 0
    local.set $cube
    local.get $shift
    i64.const -60
    i64.gt_s
    if
    local.get $qh
    local.get $unit
    f64.mul
    local.set $r
    local.get $qh
    local.get $r
    local.get $r
    f64.mul
    f64.mul
    f64.const 3
    f64.div
    local.set $cube
    end
    local.get $qh
    local.get $ql
    local.get $cube
    f64.sub
    call $rm.fastTwoSum
    local.set $vl
    local.set $vh
    local.get $swap
    local.get $xneg
    i32.or
    if
    local.get $vh
    local.get $unit
    f64.mul
    local.get $vl
    local.get $unit
    f64.mul
    local.get $swap
    local.get $xneg
    call $rm.atanQuadrant
    local.set $l
    local.set $h
    local.get $h
    return
    end
    local.get $shift
    i64.const -1077
    i64.lt_s
    if
    f64.const 0
    return
    end
    local.get $vh
    local.get $vl
    local.get $shift
    i32.const 1
    call $rm.scaleRound
    return
    end
    local.get $shift
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    local.set $unit
    local.get $qh
    local.get $unit
    f64.mul
    local.set $ah
    local.get $ql
    local.get $unit
    f64.mul
    local.set $al
    local.get $ah
    local.get $al
    call $rm.atanFast
    local.set $fl
    local.set $fh
    local.get $fh
    local.get $fl
    call $rm.fastTwoSum
    local.set $fl
    local.set $fh
    local.get $fh
    local.get $fl
    local.get $swap
    local.get $xneg
    call $rm.atanQuadrant
    local.set $gl
    local.set $gh
    local.get $gh
    local.get $gl
    local.get $gh
    f64.abs
    f64.const 2.168404344971009e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $out
    return
    end
    local.get $ah
    local.get $al
    call $rm.atanExact
    local.set $el
    local.set $eh
    local.get $eh
    local.get $el
    local.get $swap
    local.get $xneg
    call $rm.atanQuadrant
    local.set $l
    local.set $h
    local.get $h
    return
    unreachable
  )
  (func $rm.atan2 (param $y f64) (param $x f64) (result f64)
    (local $xneg i32)
    (local $ax f64)
    (local $ay f64)
    (local $r f64)
    local.get $x
    local.get $x
    f64.ne
    local.get $y
    local.get $y
    f64.ne
    i32.or
    if
    local.get $x
    local.get $y
    f64.add
    return
    end
    local.get $x
    i64.reinterpret_f64
    i64.const 63
    i64.shr_u
    i64.const 1
    i64.eq
    local.set $xneg
    local.get $x
    f64.abs
    local.set $ax
    local.get $y
    f64.abs
    local.set $ay
    f64.const 0
    local.set $r
    local.get $ay
    f64.const 0
    f64.eq
    if
    f64.const 3.141592653589793
    f64.const 0
    local.get $xneg
    select
    local.set $r
    else
    local.get $ax
    f64.const 0
    f64.eq
    if
    f64.const 1.5707963267948966
    local.set $r
    else
    local.get $ax
    f64.const inf
    f64.eq
    if
    local.get $ay
    f64.const inf
    f64.eq
    if
    f64.const 2.356194490192345
    f64.const 0.7853981633974483
    local.get $xneg
    select
    local.set $r
    else
    f64.const 3.141592653589793
    f64.const 0
    local.get $xneg
    select
    local.set $r
    end
    else
    local.get $ay
    f64.const inf
    f64.eq
    if
    f64.const 1.5707963267948966
    local.set $r
    else
    local.get $ay
    local.get $ax
    local.get $xneg
    call $rm.atan2Finite
    local.set $r
    end
    end
    end
    end
    local.get $r
    f64.neg
    local.get $r
    local.get $y
    i64.reinterpret_f64
    i64.const 63
    i64.shr_u
    i64.const 1
    i64.eq
    select
    return
    unreachable
  )
  (func $rm.atan (param $x f64) (result f64)
    local.get $x
    f64.const 1
    call $rm.atan2
    return
    unreachable
  )
  (func $rm.rootOneMinusSquare (param $x f64) (result f64 f64)
    (local $p f64)
    (local $e f64)
    (local $h f64)
    (local $l f64)
    (local $s f64)
    (local $q f64)
    (local $f f64)
    local.get $x
    local.get $x
    call $rm.twoProd
    local.set $e
    local.set $p
    f64.const 1
    local.get $p
    f64.neg
    call $rm.twoSum
    local.set $l
    local.set $h
    local.get $h
    local.get $l
    local.get $e
    f64.sub
    call $rm.fastTwoSum
    local.set $l
    local.set $h
    local.get $h
    f64.sqrt
    local.set $s
    local.get $s
    local.get $s
    call $rm.twoProd
    local.set $f
    local.set $q
    local.get $s
    local.get $h
    local.get $q
    f64.sub
    local.get $f
    f64.sub
    local.get $l
    f64.add
    f64.const 2
    local.get $s
    f64.mul
    f64.div
    call $rm.fastTwoSum
    return
    unreachable
  )
  (func $rm.atanRatio (param $nh f64) (param $nl f64) (param $dh f64) (param $dl f64) (param $xneg i32) (result f64)
    (local $swap i32)
    (local $ah f64)
    (local $al f64)
    (local $fh f64)
    (local $fl f64)
    (local $gh f64)
    (local $gl f64)
    (local $ok i32)
    (local $out f64)
    (local $eh f64)
    (local $el f64)
    (local $h f64)
    (local $l f64)
    local.get $nh
    local.get $dh
    f64.gt
    local.set $swap
    f64.const 0
    local.set $ah
    f64.const 0
    local.set $al
    local.get $swap
    if
    local.get $dh
    local.get $dl
    local.get $nh
    local.get $nl
    call $rm.ddDiv
    local.set $al
    local.set $ah
    else
    local.get $nh
    local.get $nl
    local.get $dh
    local.get $dl
    call $rm.ddDiv
    local.set $al
    local.set $ah
    end
    local.get $ah
    local.get $al
    call $rm.atanFast
    local.set $fl
    local.set $fh
    local.get $fh
    local.get $fl
    call $rm.fastTwoSum
    local.set $fl
    local.set $fh
    local.get $fh
    local.get $fl
    local.get $swap
    local.get $xneg
    call $rm.atanQuadrant
    local.set $gl
    local.set $gh
    local.get $gh
    local.get $gl
    local.get $gh
    f64.abs
    f64.const 2.168404344971009e-19
    f64.mul
    call $rm.decided
    local.set $out
    local.set $ok
    local.get $ok
    if
    local.get $out
    return
    end
    local.get $ah
    local.get $al
    call $rm.atanExact
    local.set $el
    local.set $eh
    local.get $eh
    local.get $el
    local.get $swap
    local.get $xneg
    call $rm.atanQuadrant
    local.set $l
    local.set $h
    local.get $h
    return
    unreachable
  )
  (func $rm.asin (param $x f64) (result f64)
    (local $ax f64)
    (local $r f64)
    (local $dh f64)
    (local $dl f64)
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
    f64.abs
    local.set $ax
    local.get $ax
    f64.const 1
    f64.gt
    if
    f64.const nan
    return
    end
    local.get $ax
    f64.const 7.450580596923828e-09
    f64.lt
    if
    local.get $x
    return
    end
    f64.const 1.5707963267948966
    local.set $r
    local.get $ax
    f64.const 1
    f64.lt
    if
    local.get $ax
    call $rm.rootOneMinusSquare
    local.set $dl
    local.set $dh
    local.get $ax
    f64.const 0
    local.get $dh
    local.get $dl
    i32.const 0
    call $rm.atanRatio
    local.set $r
    end
    local.get $r
    f64.neg
    local.get $r
    local.get $x
    f64.const 0
    f64.lt
    select
    return
    unreachable
  )
  (func $rm.acos (param $x f64) (result f64)
    (local $ax f64)
    (local $dh f64)
    (local $dl f64)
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
    f64.abs
    local.set $ax
    local.get $ax
    f64.const 1
    f64.gt
    if
    f64.const nan
    return
    end
    local.get $x
    f64.const 1
    f64.eq
    if
    f64.const 0
    return
    end
    local.get $x
    f64.const -1
    f64.eq
    if
    f64.const 3.141592653589793
    return
    end
    local.get $ax
    call $rm.rootOneMinusSquare
    local.set $dl
    local.set $dh
    local.get $dh
    local.get $dl
    local.get $ax
    f64.const 0
    local.get $x
    f64.const 0
    f64.lt
    call $rm.atanRatio
    return
    unreachable
  )
  (func $rm.grow (param $e0 f64) (param $e1 f64) (param $e2 f64) (param $e3 f64) (param $e4 f64) (param $e5 f64) (param $e6 f64) (param $b f64) (result f64 f64 f64 f64 f64 f64 f64 f64)
    (local $q f64)
    (local $h0 f64)
    (local $h1 f64)
    (local $h2 f64)
    (local $h3 f64)
    (local $h4 f64)
    (local $h5 f64)
    (local $h6 f64)
    local.get $b
    local.get $e0
    call $rm.twoSum
    local.set $h0
    local.set $q
    local.get $q
    local.get $e1
    call $rm.twoSum
    local.set $h1
    local.set $q
    local.get $q
    local.get $e2
    call $rm.twoSum
    local.set $h2
    local.set $q
    local.get $q
    local.get $e3
    call $rm.twoSum
    local.set $h3
    local.set $q
    local.get $q
    local.get $e4
    call $rm.twoSum
    local.set $h4
    local.set $q
    local.get $q
    local.get $e5
    call $rm.twoSum
    local.set $h5
    local.set $q
    local.get $q
    local.get $e6
    call $rm.twoSum
    local.set $h6
    local.set $q
    local.get $h0
    local.get $h1
    local.get $h2
    local.get $h3
    local.get $h4
    local.get $h5
    local.get $h6
    local.get $q
    return
    unreachable
  )
  (func $rm.sumSign (param $t0 f64) (param $t1 f64) (param $t2 f64) (param $t3 f64) (param $t4 f64) (param $t5 f64) (param $t6 f64) (param $t7 f64) (result f64)
    (local $z f64)
    (local $e1 f64)
    (local $e2 f64)
    (local $e3 f64)
    (local $e4 f64)
    (local $e5 f64)
    (local $e6 f64)
    (local $e7 f64)
    (local $top f64)
    f64.const 0
    local.set $z
    f64.const 0
    local.set $e1
    f64.const 0
    local.set $e2
    f64.const 0
    local.set $e3
    f64.const 0
    local.set $e4
    f64.const 0
    local.set $e5
    f64.const 0
    local.set $e6
    local.get $t0
    local.set $e7
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t1
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t2
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t3
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t4
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t5
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t6
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $e1
    local.get $e2
    local.get $e3
    local.get $e4
    local.get $e5
    local.get $e6
    local.get $e7
    local.get $t7
    call $rm.grow
    local.set $e7
    local.set $e6
    local.set $e5
    local.set $e4
    local.set $e3
    local.set $e2
    local.set $e1
    local.set $z
    local.get $z
    local.set $top
    local.get $e1
    f64.const 0
    f64.ne
    if
    local.get $e1
    local.set $top
    end
    local.get $e2
    f64.const 0
    f64.ne
    if
    local.get $e2
    local.set $top
    end
    local.get $e3
    f64.const 0
    f64.ne
    if
    local.get $e3
    local.set $top
    end
    local.get $e4
    f64.const 0
    f64.ne
    if
    local.get $e4
    local.set $top
    end
    local.get $e5
    f64.const 0
    f64.ne
    if
    local.get $e5
    local.set $top
    end
    local.get $e6
    f64.const 0
    f64.ne
    if
    local.get $e6
    local.set $top
    end
    local.get $e7
    f64.const 0
    f64.ne
    if
    local.get $e7
    local.set $top
    end
    local.get $top
    return
    unreachable
  )
  (func $rm.midpointSign (param $u f64) (param $v f64) (param $d f64) (param $g f64) (result f64)
    (local $p1 f64)
    (local $e1 f64)
    (local $p2 f64)
    (local $e2 f64)
    (local $p3 f64)
    (local $e3 f64)
    local.get $u
    local.get $u
    call $rm.twoProd
    local.set $e1
    local.set $p1
    local.get $v
    local.get $v
    call $rm.twoProd
    local.set $e2
    local.set $p2
    local.get $d
    local.get $d
    call $rm.twoProd
    local.set $e3
    local.set $p3
    local.get $p1
    local.get $e1
    local.get $p2
    local.get $e2
    local.get $p3
    f64.neg
    local.get $e3
    f64.neg
    local.get $d
    local.get $g
    f64.mul
    f64.neg
    f64.const 0.25
    local.get $g
    f64.mul
    local.get $g
    f64.mul
    f64.neg
    call $rm.sumSign
    return
    unreachable
  )
  (func $rm.hypotRoot (param $u f64) (param $v f64) (result f64 f64)
    (local $p1 f64)
    (local $e1 f64)
    (local $p2 f64)
    (local $e2 f64)
    (local $sh f64)
    (local $t f64)
    (local $sl f64)
    (local $r f64)
    (local $q f64)
    (local $f f64)
    local.get $u
    local.get $u
    call $rm.twoProd
    local.set $e1
    local.set $p1
    local.get $v
    local.get $v
    call $rm.twoProd
    local.set $e2
    local.set $p2
    local.get $p1
    local.get $p2
    call $rm.twoSum
    local.set $t
    local.set $sh
    local.get $t
    local.get $e1
    local.get $e2
    f64.add
    f64.add
    local.set $sl
    local.get $sh
    f64.sqrt
    local.set $r
    local.get $r
    local.get $r
    call $rm.twoProd
    local.set $f
    local.set $q
    local.get $r
    local.get $sh
    local.get $q
    f64.sub
    local.get $f
    f64.sub
    local.get $sl
    f64.add
    f64.const 2
    local.get $r
    f64.mul
    f64.div
    return
    unreachable
  )
  (func $rm.hypotSubnormal (param $x f64) (param $y f64) (result f64)
    (local $u f64)
    (local $v f64)
    (local $r f64)
    (local $c f64)
    (local $n f64)
    (local $d f64)
    (local $k f64)
    (local $f f64)
    (local $below f64)
    local.get $x
    i64.reinterpret_f64
    f64.convert_i64_s
    local.set $u
    local.get $y
    i64.reinterpret_f64
    f64.convert_i64_s
    local.set $v
    local.get $u
    local.get $v
    call $rm.hypotRoot
    local.set $c
    local.set $r
    local.get $r
    call $rm.nearest
    local.set $n
    local.get $r
    local.get $n
    f64.sub
    local.get $c
    f64.add
    local.set $d
    local.get $d
    call $rm.nearest
    local.set $k
    local.get $d
    local.get $k
    f64.sub
    local.set $f
    local.get $n
    local.get $k
    f64.add
    local.set $n
    local.get $f
    f64.abs
    f64.const 0.5
    local.get $r
    f64.const 3.1554436208840472e-30
    f64.mul
    f64.const 2.220446049250313e-16
    f64.add
    f64.sub
    f64.gt
    if
    local.get $n
    f64.const 1
    f64.const 0
    local.get $f
    f64.const 0
    f64.lt
    select
    f64.sub
    local.set $below
    local.get $below
    f64.const 1
    f64.const 0
    local.get $u
    local.get $v
    local.get $below
    f64.const 1
    call $rm.midpointSign
    f64.const 0
    f64.gt
    select
    f64.add
    local.set $n
    end
    local.get $n
    i64.trunc_f64_s
    f64.reinterpret_i64
    return
    unreachable
  )
  (func $rm.hypot (param $x f64) (param $y f64) (result f64)
    (local $ax f64)
    (local $ay f64)
    (local $big f64)
    (local $small f64)
    (local $e i64)
    (local $e1 i64)
    (local $e2 i64)
    (local $u f64)
    (local $v f64)
    (local $r f64)
    (local $c f64)
    (local $lo f64)
    (local $hi f64)
    (local $out f64)
    (local $s f64)
    local.get $x
    f64.abs
    local.set $ax
    local.get $y
    f64.abs
    local.set $ay
    local.get $ax
    f64.const inf
    f64.eq
    local.get $ay
    f64.const inf
    f64.eq
    i32.or
    if
    f64.const inf
    return
    end
    local.get $ax
    local.get $ax
    f64.ne
    local.get $ay
    local.get $ay
    f64.ne
    i32.or
    if
    local.get $x
    local.get $y
    f64.add
    return
    end
    local.get $ay
    local.get $ax
    local.get $ax
    local.get $ay
    f64.lt
    select
    local.set $big
    local.get $ax
    local.get $ay
    local.get $ax
    local.get $ay
    f64.lt
    select
    local.set $small
    local.get $small
    f64.const 0
    f64.eq
    if
    local.get $big
    return
    end
    local.get $big
    f64.const 2.2250738585072014e-308
    f64.lt
    if
    local.get $big
    local.get $small
    call $rm.hypotSubnormal
    return
    end
    local.get $small
    local.get $big
    f64.const 3.725290298461914e-09
    f64.mul
    f64.le
    if
    local.get $big
    return
    end
    local.get $big
    i64.reinterpret_f64
    i64.const 52
    i64.shr_u
    i64.const 2047
    i64.and
    i64.const 1023
    i64.sub
    local.set $e
    local.get $e
    i64.const 2
    i64.div_s
    local.set $e1
    local.get $e
    local.get $e1
    i64.sub
    local.set $e2
    local.get $big
    i64.const 1023
    local.get $e1
    i64.sub
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    i64.const 1023
    local.get $e2
    i64.sub
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    local.set $u
    local.get $small
    i64.const 1023
    local.get $e1
    i64.sub
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    i64.const 1023
    local.get $e2
    i64.sub
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    local.set $v
    local.get $u
    local.get $v
    call $rm.hypotRoot
    local.set $c
    local.set $r
    local.get $r
    local.get $c
    local.get $r
    f64.const 3.1554436208840472e-30
    f64.mul
    f64.sub
    f64.add
    local.set $lo
    local.get $r
    local.get $c
    local.get $r
    f64.const 3.1554436208840472e-30
    f64.mul
    f64.add
    f64.add
    local.set $hi
    local.get $lo
    local.set $out
    local.get $lo
    local.get $hi
    f64.ne
    if
    local.get $u
    local.get $v
    local.get $lo
    local.get $hi
    local.get $lo
    f64.sub
    call $rm.midpointSign
    local.set $s
    local.get $hi
    local.get $lo
    local.get $s
    f64.const 0
    f64.gt
    local.get $s
    f64.const 0
    f64.eq
    local.get $lo
    i64.reinterpret_f64
    i64.const 1
    i64.and
    i64.const 1
    i64.eq
    i32.and
    i32.or
    select
    local.set $out
    end
    local.get $out
    local.get $e1
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
    local.get $e2
    i64.const 1023
    i64.add
    i64.const 52
    i64.shl
    f64.reinterpret_i64
    f64.mul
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
    (local $zero f64)
    (local $neg f64)
    (local $three f64)
    (local $four f64)
    (local $two f64)
    (local $__t0 i32)
    (local $__t1 i32)
    (local $__t2 i32)
    (local $__t3 i32)
    (local $__t4 i32)
    (local.set $one (f64.const 1.0))
    (local.set $zero (f64.const 0.0))
    (local.set $neg (f64.const -1.0))
    (local.set $three (f64.const 3.0))
    (local.set $four (f64.const 4.0))
    (local.set $two (f64.const 2.0))
    (drop (block (result i32) (block (call $print_str (local.tee $__t0 (call $_doubleText (call $atan (local.get $one))))) (call $__free (local.get $__t0))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t1 (call $_doubleText (call $asin (local.get $one))))) (call $__free (local.get $__t1))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t2 (call $_doubleText (call $acos (local.get $one))))) (call $__free (local.get $__t2))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t3 (call $_doubleText (call $atan2 (local.get $one) (local.get $neg))))) (call $__free (local.get $__t3))) (i32.const 0)))
    (drop (block (result i32) (block (call $print_str (local.tee $__t4 (call $_doubleText (call $hypot (local.get $three) (local.get $four))))) (call $__free (local.get $__t4))) (i32.const 0)))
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
  (data (i32.const 1072) "\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\9b\72\bb\5b\55\ff\8f\3f\50\ff\4d\9d\c3\20\22\bc\25\76\a9\bb\55\fd\9f\3f\2c\91\44\14\43\ec\35\bc\2a\da\30\84\81\fb\a7\3f\05\f1\94\f7\f8\6e\08\bc\ea\fd\2c\b7\5b\f5\af\3f\1d\3f\d2\86\4d\93\3c\bc\9d\55\7c\0e\9f\f5\b3\3f\47\f8\5d\28\ce\c4\5a\3c\0f\f1\02\26\18\ee\b7\3f\98\3d\0c\4c\65\fb\5c\bc\c3\07\6f\be\9e\e3\bb\3f\87\59\a0\29\8f\7b\5f\3c\6e\2f\ac\9a\ba\d5\bf\3f\17\0c\76\86\76\d3\4c\bc\27\37\04\fb\fa\e1\c1\3f\8c\cf\da\14\59\48\4b\bc\6c\62\c6\e8\ee\d6\c3\3f\1b\28\e9\0c\3b\1a\66\3c\6a\c2\3e\1e\81\c9\c5\3f\3d\0f\01\2c\ab\54\50\bc\02\5b\ce\4b\7b\b9\c7\3f\ca\81\f8\b4\b0\47\53\3c\26\86\6c\e9\a8\a6\c9\3f\8e\34\b4\e7\01\f6\4c\3c\a2\60\92\52\d7\90\cb\3f\ab\e5\e0\d2\10\7b\21\3c\36\57\20\df\d5\77\cd\3f\7e\59\34\15\8d\64\6c\3c\dd\80\2c\f9\75\5b\cf\3f\bd\af\f7\3c\6e\ab\68\3c\62\63\d8\97\c5\9d\d0\3f\65\b8\0c\39\47\2e\76\3c\78\f1\0b\a3\f5\8b\d1\3f\f9\1b\8b\74\a4\0c\63\3c\46\ef\57\20\37\78\d2\3f\81\fc\6d\d3\cd\77\70\bc\cc\eb\07\37\77\62\d3\3f\d8\72\b6\44\a5\63\69\bc\0a\af\c2\36\a4\4a\d4\3f\ba\b3\55\3c\e4\d5\75\bc\4a\cd\51\99\ad\30\d5\3f\82\40\88\80\64\56\62\bc\e2\cf\09\03\84\14\d6\3f\00\1f\71\15\57\72\7a\bc\f1\de\e4\41\19\f6\d6\3f\18\e9\f6\e6\aa\63\7c\bc\f7\b3\63\4b\60\d5\d7\3f\9a\24\2b\5c\88\9c\76\3c\25\1b\4a\39\4d\b2\d8\3f\a8\8f\74\a3\0b\6d\7b\3c\18\6b\4d\45\d5\8c\d9\3f\77\0a\fd\88\c9\e6\79\3c\fd\23\cc\c3\ee\64\da\3f\ff\b7\50\1b\ec\4d\72\bc\6c\5c\a6\1d\91\3a\db\3f\40\50\ca\b1\87\e1\7a\3c\f0\c9\4e\c9\b4\0d\dc\3f\34\4c\93\70\ce\c1\7c\bc\51\13\2c\43\53\de\dc\3f\ad\f1\18\44\fa\2c\7a\bc\4f\bb\61\05\67\ac\dd\3f\e2\65\2f\22\7f\2b\7a\3c\34\5a\17\7f\eb\77\de\3f\35\34\bf\c1\3d\e5\70\3c\18\14\54\0b\dd\40\df\3f\23\2a\38\dc\92\39\6a\bc\0c\a4\c1\73\9c\03\e0\3f\93\d5\c9\49\c9\32\8b\bc\d0\30\db\94\7e\65\e0\3f\e6\49\63\5f\49\5b\7d\bc\da\43\5b\5b\14\c6\e0\3f\4f\40\b5\13\fa\74\59\3c\a9\d2\fb\9b\5d\25\e1\3f\35\ee\c0\e1\ae\bd\52\bc\13\7c\be\88\5a\83\e1\3f\01\c3\00\ec\1c\62\8c\3c\b4\fe\de\ab\0b\e0\e1\3f\8f\66\7a\28\df\28\59\bc\6a\9e\cc\e2\71\3b\e2\3f\4e\22\38\9f\1c\42\6c\3c\31\8e\30\59\8e\95\e2\3f\87\c0\c6\b0\73\9e\70\bc\ca\cb\06\84\62\ee\e2\3f\8d\cf\f0\9f\5e\5d\8c\3c\bb\37\ce\1c\f0\45\e3\3f\02\11\c7\37\11\02\81\3c\1a\17\d4\1c\39\9c\e3\3f\46\bf\d8\31\43\30\82\bc\f4\96\9e\b8\3f\f1\e3\3f\f0\44\26\49\8b\cf\7e\3c\56\5b\79\5b\06\45\e4\3f\c8\79\3f\16\d0\76\7f\bc\e1\9e\26\a3\8f\97\e4\3f\58\a4\f2\87\9a\41\72\3c\04\ec\b6\5b\de\e8\e4\3f\6c\79\b3\be\3d\a3\84\3c\1f\06\89\7b\f5\38\e5\3f\0c\52\da\ab\74\bb\81\bc\bb\2f\73\1f\d8\87\e5\3f\50\a9\c5\d8\c9\e5\75\bc\18\9b\16\87\89\d5\e5\3f\ca\e7\c5\4b\8e\02\60\3c\8e\7b\5d\11\0d\22\e6\3f\c1\e8\0e\35\85\b7\62\bc\87\e0\23\39\66\6d\e6\3f\ba\bb\e8\eb\6f\ea\76\bc\99\3d\0b\92\98\b7\e6\3f\0e\c5\88\61\38\80\8a\bc\34\46\78\c5\a7\00\e7\3f\f6\de\aa\25\4d\c3\78\bc\0f\8e\ba\8f\97\48\e7\3f\a1\84\58\16\a6\b2\47\3c\5e\31\5d\bd\6b\8f\e7\3f\40\37\80\89\a0\06\84\3c\93\a0\9f\28\28\d5\e7\3f\a9\3a\2f\1e\82\60\85\3c\4d\8a\15\b7\d0\19\e8\3f\17\b9\d3\29\62\f7\7b\bc\c5\c2\6c\57\69\5d\e8\3f\c3\b8\c8\7f\6e\b6\66\3c\f8\f1\57\ff\f5\9f\e8\3f\1b\7a\17\5e\9a\5b\85\bc\5e\c0\9c\a9\7a\e1\e8\3f\61\2f\04\ab\82\c1\7e\bc\18\2d\44\54\fb\21\e9\3f\07\5c\14\33\26\a6\81\3c\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\6e\2f\ac\9a\ba\d5\bf\3f\17\0c\76\86\76\d3\4c\bc\dd\80\2c\f9\75\5b\cf\3f\bd\af\f7\3c\6e\ab\68\3c\f1\de\e4\41\19\f6\d6\3f\18\e9\f6\e6\aa\63\7c\bc\4f\bb\61\05\67\ac\dd\3f\e2\65\2f\22\7f\2b\7a\3c\b4\fe\de\ab\0b\e0\e1\3f\8f\66\7a\28\df\28\59\bc\e1\9e\26\a3\8f\97\e4\3f\58\a4\f2\87\9a\41\72\3c\34\46\78\c5\a7\00\e7\3f\f6\de\aa\25\4d\c3\78\bc\18\2d\44\54\fb\21\e9\3f\07\5c\14\33\26\a6\81\3c")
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