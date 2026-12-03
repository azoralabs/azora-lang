// Compile failures: broken invariants, failed preconditions, and the runtime errors whose
// message can reach output. One plain struct, thrown by value; it inherits
// from nothing (CPP_PORT_PLAN.md §6.6).
#pragma once

#include <string>

namespace azora {

enum class FailureKind {
    IllegalState,       // a broken invariant or an unsupported construct
    IllegalArgument,    // a failed precondition
    NumberFormat,       // malformed number text
    IndexOutOfBounds,   // an index outside a list
    NoSuchElement,      // a missing element (first(), single(), a missing map key)
    ClassCast,          // a node or type of an unexpected kind
    NullPointer,        // a required value that is absent
    StackOverflow,      // recursion deeper than the stack (base/stack_guard.h)
    GpuCompile,         // a GPU program the GPU compiler rejects (a failed precondition)
    UnsupportedOperation, // an operation a value does not support (reducing an empty list)
};

struct CompileFailure {
    FailureKind kind;
    std::string message;
};

/** Fails with IllegalState [message]. */
[[noreturn]] void fail(std::string message);

/** Fails with IllegalArgument [message]. */
[[noreturn]] void failArgument(std::string message);

/** A failure of a given kind, for runtime exceptions whose text reaches output. */
[[noreturn]] void failWith(FailureKind kind, std::string message);

/** Code no input can reach: every kind is handled above it. */
[[noreturn]] void unreachable(const char* where);

#define AZORA_UNREACHABLE() ::azora::unreachable(__func__)

}  // namespace azora
