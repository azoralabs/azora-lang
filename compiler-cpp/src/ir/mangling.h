// Port of ir/Mangling.kt - in part: the Intrinsics names and the member and
// constructor symbols symbol collection registers. The rest (memberSymbol,
// sourceSymbol, operator symbols) arrives with the IR generator (stage 6).
#pragma once

#include <string>
#include <vector>

namespace azora {

/** Kotlin `object Intrinsics`: the language's names for what the library declares. */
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

/** How many of [names] are `ctor`. */
int ctorCount(const std::vector<std::string>& names);

}  // namespace azora
