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
  (memory (export "memory") 16)
  (global $__free_lists i32 (i32.const 1056))
  (global $__heap (mut i32) (i32.const 1184))
  (func $main
    (local $n i32)
    (local.set $n (i32.const 10))
    (if (i32.eq (i32.rem_s (local.get $n) (i32.const 15)) (i32.const 0))
      (then
        (drop (block (result i32) (call $print_str (i32.const 1024)) (i32.const 0)))
      )
      (else
        (if (i32.eq (i32.rem_s (local.get $n) (i32.const 3)) (i32.const 0))
          (then
            (drop (block (result i32) (call $print_str (i32.const 1036)) (i32.const 0)))
          )
          (else
            (if (i32.eq (i32.rem_s (local.get $n) (i32.const 5)) (i32.const 0))
              (then
                (drop (block (result i32) (call $print_str (i32.const 1044)) (i32.const 0)))
              )
              (else
                (drop (block (result i32) (call $print_i32 (local.get $n)) (i32.const 0)))
              ))
          ))
      ))
  )
  (data (i32.const 1024) "\08\00\00\00FizzBuzz")
  (data (i32.const 1036) "\04\00\00\00Fizz")
  (data (i32.const 1044) "\04\00\00\00Buzz")
  (export "main" (func $main))
)