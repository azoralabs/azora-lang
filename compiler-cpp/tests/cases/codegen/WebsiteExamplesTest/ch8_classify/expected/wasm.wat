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
  (func $classify (param $score i32) (result i32)
    (if (i32.ge_s (local.get $score) (i32.const 90))
      (then
        (return (i32.const 1024))
      )
      (else
        (if (i32.ge_s (local.get $score) (i32.const 80))
          (then
            (return (i32.const 1032))
          )
          (else
            (if (i32.ge_s (local.get $score) (i32.const 70))
              (then
                (return (i32.const 1040))
              )
              (else
                (return (i32.const 1048))
              ))
          ))
      ))
    unreachable
  )
  (func $main
    (drop (block (result i32) (call $print_str (i32.const 1032)) (i32.const 0)))
    (drop (block (result i32) (call $print_str (i32.const 1048)) (i32.const 0)))
  )
  (data (i32.const 1024) "\01\00\00\00A")
  (data (i32.const 1032) "\01\00\00\00B")
  (data (i32.const 1040) "\01\00\00\00C")
  (data (i32.const 1048) "\01\00\00\00F")
  (export "classify" (func $classify))
  (export "main" (func $main))
)