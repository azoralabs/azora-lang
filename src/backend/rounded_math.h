// The correctly rounded math functions, computed by one routine on every
// backend. The routines are written once, in a small kernel language
// (rounded_math_kernels.cpp): the interpreter runs that text, and the
// WebAssembly and native backends translate it operation for operation. Each
// operation is an IEEE double or 64-bit integer operation with a single
// rounding, and nothing fuses or reorders them, so the three agree to the bit.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace azora {
namespace RoundedMath {

/** A function computed by its own correctly rounded routine. */
enum class Function { Sin, Cos, Tan, Asin, Acos, Atan, Atan2, Sinh, Cosh, Tanh, Exp, Exp2, Log, Log2, Log10, Pow, Cbrt, Hypot };

/** The function a math bridge names by its own name (`sin`, `powr`, …), if one does. */
std::optional<Function> named(std::string_view name);

/** How many Double arguments [function] takes: 1 or 2. */
int arity(Function function);

/** The routine's name: `sin` … `hypot`; emitted code calls `rm.<name>`. */
const char* nameOf(Function function);

/** [function] of [x] (and [y]), as the interpreter computes it. */
double evaluate(Function function, double x, double y = 0.0);

/** The WebAssembly side: the routines and the tables they read. */
struct WasmRuntime {
    /** `(func $rm.<name> …)` for every routine the used ones need. */
    std::string functions;
    /** The `(data …)` segment that loads their tables. */
    std::string data;
    /** How many bytes the tables take, from the address given. */
    int32_t size = 0;
};

/** The routines [used] needs, their tables loaded at [address] (a multiple of 8). */
WasmRuntime wasmRuntime(const std::vector<Function>& used, int32_t address);

/** LLVM IR defining `@rm.<name>` for [used], with every routine and table they need. */
std::string llvmRuntime(const std::vector<Function>& used);

/**
 * The `declare` lines of the intrinsics that runtime calls (`@llvm.sqrt.f64`),
 * for the module to declare once among its own.
 */
std::vector<std::string> llvmDeclarations(const std::vector<Function>& used);

/** The kernel text. */
extern const char* const kernelText;

}  // namespace RoundedMath
}  // namespace azora
