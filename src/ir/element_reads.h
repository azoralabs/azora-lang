// Which array parameters of a function may have
// their elements read. An erased generic body reads `Array<T>` in erased
// slots, so a concrete array laid out at another width can be handed to it
// only when the body never reaches an element. The answer is conservative.
#pragma once

#include "base/ordered.h"
#include "ir/ir.h"

#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace azora {

struct ElementReads {
    ElementReads() = default;
    /**
     * [given]: what functions compiled elsewhere read, by name - a package
     * interface's functions are declared without their bodies.
     */
    ElementReads(const std::vector<const IrFunction*>& functions, OrderedMap<std::string, OrderedSet<int32_t>> given = {});

    /** True when [function] may read the elements of its parameter [index]. */
    bool readsElements(const std::string& function, int32_t index);

    /** The parameters of [function] whose elements it may read; none for a function this program does not define. */
    std::optional<OrderedSet<int32_t>> readersOf(const std::string& function);

    OrderedMap<std::string, OrderedSet<int32_t>> given;
    std::unordered_map<std::string, const IrFunction*> byName;
    std::unordered_map<std::string, OrderedSet<int32_t>> known;
    std::unordered_set<std::string> examining;

    OrderedSet<int32_t> readers(const IrFunction& fn);
    bool reads(const IrStmt& stmt, const std::string& name);
    bool readsAny(const std::vector<IrStmt>* stmts, const std::string& name);
    bool reads(const IrExpr& expr, const std::string& name);
};

}  // namespace azora
