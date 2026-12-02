// Frees what each function and test owns -
// owned bindings at every exit, replaced values on assignment, temporaries
// after the calls they were lent to - and works out, by function, which
// parameters it keeps or hands back and whether its results are new.
#pragma once

#include "base/arena.h"
#include "base/ordered.h"
#include "ir/ir.h"

#include <functional>
#include <string>

namespace azora {
namespace OwnershipCleanup {

/**
 * What a function's code tells its callers about ownership, by function: the
 * parameters it keeps, those it hands back, and whether its results are new
 * allocations (fresh). A package interface's functions are given these.
 */
struct Facts {
    OrderedMap<std::string, OrderedSet<int32_t>> kept;
    OrderedMap<std::string, OrderedSet<int32_t>> returned;
    OrderedSet<std::string> fresh;
};

IrProgram lower(Arena& arena, const IrProgram& program, const std::function<bool(const std::string&)>& returnsBorrow,
                const std::function<bool(const IrType&)>& transferredByValue, const std::function<bool(const IrType&)>& copied,
                const std::function<bool(const std::string&)>& variadic, const Facts& given,
                const std::function<void(const Facts&)>& report);

}  // namespace OwnershipCleanup
}  // namespace azora
