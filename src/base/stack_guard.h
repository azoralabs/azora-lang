// Stack-overflow detection: unbounded recursion in a pass (compile-time
// evaluation of `func f(): Int { return f() }`) ends in a CompileFailure of
// kind StackOverflow raised shortly before the native stack would run out,
// instead of a crash. The exact depth is not part of the contract; only that
// recursion without end fails this way.
#pragma once

#include <cstddef>

namespace azora {

/** Records the calling thread's stack position as its base: call once, first thing in main. */
void initStackGuard();

/** Records the calling thread's stack position as its base, for a thread started with [stackSize] bytes of stack. */
void initStackGuard(std::size_t stackSize);

/** Whether the calling thread's stack is within a margin of its limit (false on a thread never initialized). */
bool stackExhausted();

/** Fails with StackOverflow when the stack is within a margin of its OS limit. */
void checkStack();

}  // namespace azora
