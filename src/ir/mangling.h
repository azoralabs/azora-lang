// The Intrinsics names, the member and constructor
// symbols, and the backend-legal spelling of operator members.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azora {

struct SymbolTable;
struct FuncDecl;
enum class IrBinaryOp : uint8_t;

/** The language's names for what the library declares. */
namespace Intrinsics {
inline const char* const PRINT = "print";
inline const char* const PRINTLN = "println";
inline const char* const TO_STRING = "toString";
inline const char* const ARRAY_FILL = "Array_fill";
inline const char* const ARRAY = "Array";
inline const char* const TUPLE = "Tuple";
inline const char* const NULL_COALESCE = "__nullCoalesce";
inline const char* const INDEXED = "Indexed";
inline const char* const RANGE = "Range";
inline const char* const STEP = "Step";
inline const char* const CANCEL = "concurrency_cancel";
/** Runtime functions whose behaviour the backends supply despite ordinary library bodies. */
inline bool isRuntime(const std::string& name) { return name == TO_STRING || name == CANCEL; }
}  // namespace Intrinsics

/** [symbol] written the way the source writes it (`std__println` -> `std::println`); a leading `__` is left alone. */
std::string sourceSymbol(const std::string& symbol);

/** A member's function name with every operator character spelled as a word (`oper+` -> `oper_plus`). */
std::string mangleMethodSymbol(const std::string& name);

/** The symbol a `ctor` is emitted under: plain when it is the type's only one, by arity otherwise. */
std::string ctorSymbol(const std::string& typeName, int arity, bool repeated, bool overloaded);

/** The factory a construction call resolves to. */
std::string ctorFactorySymbol(const std::string& typeName, int arity, bool repeated = false);

/** The function that runs a receiver-only `ctor .()` on a value just built and hands it back. */
std::string ctorRunSymbol(const std::string& typeName);

/** The member name a binary operator is declared under (`oper+` for `+`), or none. */
std::optional<std::string> binaryOperatorSymbol(IrBinaryOp op);

/** The function an `impl` (or `solo`) member [method] of [typeName] is lowered to. */
std::string memberSymbol(const std::string& typeName, const FuncDecl& method, bool overloadedCtors);

/** How many of [names] are `ctor`. */
int ctorCount(const std::vector<std::string>& names);

/**
 * Whether [symbol] names [local]: itself, or a scoped spelling of it (`std__x`,
 * or the IR's `__std_x`). Lets a backend intercept a builtin without naming the
 * scope the standard library declares it in.
 */
bool symbolDenotes(const std::string& symbol, const std::string& local);

/** The symbol of [typeName]'s `ctor .()` (the ctor taking only its receiver), or none. */
std::optional<std::string> receiverOnlyCtorSymbol(const std::string& typeName, const SymbolTable& table);

}  // namespace azora
