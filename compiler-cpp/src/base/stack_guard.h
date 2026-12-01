// The JVM's StackOverflowError, reproduced: unbounded recursion in a Kotlin
// pass (compile-time evaluation of `func f(): Int { return f() }`) ends in a
// catchable error there, and here in a CompileFailure of kind StackOverflow
// raised shortly before the native stack would run out. Where exactly the
// JVM's stack ends differs from the native one; only that recursion without
// end fails the same way is reproduced.
#pragma once

namespace azora {

/** Records the calling thread's stack position as its base: call once, first thing in main. */
void initStackGuard();

/** Fails with StackOverflow when the stack is within a margin of its OS limit. */
void checkStack();

}  // namespace azora
