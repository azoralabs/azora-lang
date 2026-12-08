// TypeResolver: : live borrows and
// their conflicts, moves (branch and loop rules, `take`/`lend` against borrowed
// parameters, field moves), capture modes, owned-place spellings.
#include "semantic/type_resolver.h"

#include "base/collections.h"
#include "base/text.h"
#include "frontend/ast_util.h"

#include <algorithm>
#include <cctype>

namespace azora {

std::vector<TypeResolver::ActiveBorrow> TypeResolver::liveBorrowsOf(const std::string& owner) {
    std::vector<std::string> gone;
    for (const auto& [holder, borrow] : activeBorrows) {
        if (!table.lookupVariable(holder)) gone.push_back(holder);
    }
    for (const std::string& holder : gone) activeBorrows.remove(holder);
    std::vector<ActiveBorrow> out;
    for (const auto& [holder, borrow] : activeBorrows) {
        if (borrow.owner == owner) out.push_back(borrow);
    }
    for (const ActiveBorrow& borrow : pendingBorrows) {
        if (borrow.owner == owner) out.push_back(borrow);
    }
    return out;
}

void TypeResolver::checkBorrowConflict(const std::string& owner, bool exclusive, int32_t line) {
    std::vector<ActiveBorrow> live = liveBorrowsOf(owner);
    auto conflict = std::find_if(live.begin(), live.end(), [&](const ActiveBorrow& b) { return exclusive || b.exclusive; });
    if (conflict == live.end()) return;
    std::string existing = conflict->exclusive ? "a mutable borrow" : "a shared borrow";
    std::string attempted = exclusive ? "mutably" : "immutably";
    errors.push_back("line " + str(line) + ": cannot borrow '" + owner + "' " + attempted + " - " + existing + " of it is still active from line " +
                     str(conflict->line) + "; a mutable borrow must be exclusive for its lifetime");
}

void TypeResolver::checkNotMutablyBorrowed(const std::string& name, int32_t line) {
    std::vector<ActiveBorrow> live = liveBorrowsOf(name);
    auto exclusive = std::find_if(live.begin(), live.end(), [](const ActiveBorrow& b) { return b.exclusive; });
    if (exclusive == live.end()) return;
    errors.push_back("line " + str(line) + ": cannot use '" + name + "' while a mutable borrow of it is active from line " + str(exclusive->line) +
                     "; the borrow is exclusive for its lifetime");
}

OrderedMap<std::string, int32_t> TypeResolver::inBranch(const std::function<void()>& body) {
    OrderedMap<std::string, int32_t> before = movedBindings;
    body();
    OrderedMap<std::string, int32_t> made;
    for (const auto& [name, line] : movedBindings) {
        if (!before.contains(name)) made.set(name, line);
    }
    movedBindings = std::move(before);
    return made;
}

void TypeResolver::inLoop(const std::function<void()>& body) {
    OrderedSet<std::string> enclosing = table.enclosingVariableNames();
    for (const auto& [name, line] : inBranch(body)) {
        if (!enclosing.contains(name)) continue;
        errors.push_back("line " + str(line) + ": '" + name +
                         "' is moved inside a loop, so the next iteration would use a value that is gone; move it after the loop, or create an "
                         "independent value with '" +
                         name + ".clone()'");
    }
}

void TypeResolver::checkNotGivenToBorrow(const Expr& arg, int32_t index, const FunctionSymbol& func, const std::string& callee, int32_t line) {
    const ExprIsolated* isolated = as<ExprIsolated>(arg);
    if (!isolated || (isolated->op != OwnershipOp::TAKE && isolated->op != OwnershipOp::LEND)) return;
    std::string name = index >= 0 && (size_t)index < func.paramNames.size() ? func.paramNames[(size_t)index] : str(index + 1);
    std::string sigil = func.exclusiveParams.contains(index) ? "!" : "&";
    const ExprIdentifier* operand = as<ExprIdentifier>(isolated->value);
    std::string fix = operand ? "'" + operand->name + "." + sigil + "'" : "it with '." + sigil + "'";
    errors.push_back("line " + str(line) + ": cannot " + spelling(isolated->op) + " " + (operand ? "'" + operand->name + "'" : std::string("a value")) +
                     " to parameter '" + name + "' of '" + callee +
                     "' - the parameter borrows, so it never takes ownership and the value would be given away for nothing; write " + fix +
                     " to borrow it for the call");
}

bool TypeResolver::isLend(const Expr& arg) {
    const ExprIsolated* isolated = as<ExprIsolated>(arg);
    return isolated && isolated->op == OwnershipOp::LEND;
}

void TypeResolver::checkLend(const Expr& arg, int32_t index, const FunctionSymbol& func, const std::string& callee, int32_t line) {
    std::string name = index >= 0 && (size_t)index < func.paramNames.size() ? func.paramNames[(size_t)index] : str(index + 1);
    bool returns = func.returnedParams.contains(index);
    if (isLend(arg) && !returns) {
        errors.push_back("line " + str(line) + ": cannot lend to parameter '" + name + "' of '" + callee +
                         "' - it does not give ownership back; declare it '" + name + ": return …' to lend to it, or write 'take' to give the value away");
    } else if (returns && !isLend(arg)) {
        errors.push_back("line " + str(line) + ": parameter '" + name + "' of '" + callee +
                         "' gives ownership back, so its argument is lent; write 'lend' before it");
    }
}

void TypeResolver::recordMove(const Expr& target, int32_t line) {
    std::optional<std::string> name = movableRootName(target);
    if (!name) return;
    movedBindings.set(*name, line);
}

std::optional<std::string> TypeResolver::movablePath(const Expr& target) {
    switch (target.kind()) {
        case ExprKind::Identifier: {
            const std::string& name = cast<ExprIdentifier>(target).name;
            return table.lookupVariable(name) ? std::optional<std::string>(name) : std::nullopt;
        }
        case ExprKind::Member: {
            const ExprMember& member = cast<ExprMember>(target);
            std::optional<std::string> base = movablePath(member.target);
            if (!base) return std::nullopt;
            return *base + "." + member.name;
        }
        case ExprKind::Grouping: return movablePath(cast<ExprGrouping>(target).expr);
        default: return std::nullopt;
    }
}

const ExprIdentifier* TypeResolver::pathRoot(const Expr& target) {
    switch (target.kind()) {
        case ExprKind::Identifier: return &cast<ExprIdentifier>(target);
        case ExprKind::Member: return pathRoot(cast<ExprMember>(target).target);
        case ExprKind::Grouping: return pathRoot(cast<ExprGrouping>(target).expr);
        default: return nullptr;
    }
}

void TypeResolver::checkFieldMoveAccess(const Expr& target, OwnershipOp op, int32_t line) {
    if (!is<ExprMember>(target)) return;
    const ExprIdentifier* root = pathRoot(target);
    if (!root) return;
    const std::string& owner = root->name;
    std::optional<std::string> reason;
    if (sharedBorrowedNames.contains(owner)) {
        reason = "'" + owner + "' is a shared borrow, which may not be changed";
    } else if (borrowedNames.contains(owner)) {
        reason = std::nullopt;
    } else if (const ActiveBorrow* active = activeBorrows.get(owner); active && !active->exclusive) {
        reason = "'" + owner + "' is a shared borrow of '" + active->owner + "', which may not be changed";
    }
    if (!reason) return;
    std::optional<std::string> path = movablePath(target);
    errors.push_back("line " + str(line) + ": cannot " + spelling(op) + " '" + (path ? *path : std::string("null")) + "' - " + *reason +
                     "; take an exclusive borrow of '" + owner + "' to move a field out of it");
}

std::optional<std::string> TypeResolver::movableRootName(const Expr& target) {
    if (const ExprIdentifier* id = as<ExprIdentifier>(target)) {
        return table.lookupVariable(id->name) ? std::optional<std::string>(id->name) : std::nullopt;
    }
    // `take self.database` moves the field, not the owner; the owner stays
    // usable, so nothing is recorded against it (see the ownership model's
    // "moving out of fields" - the field's own state is left to a later pass).
    if (const ExprGrouping* grouping = as<ExprGrouping>(target)) return movableRootName(grouping->expr);
    return std::nullopt;
}

bool TypeResolver::isBoundInsideCurrentLambda(const std::string& name) {
    if (lambdaFrames.empty()) return false;
    const LambdaFrame& frame = lambdaFrames.back();
    if (frame.inferred.contains(name)) return true;
    std::optional<int32_t> index = table.variableScopeIndex(name);
    if (!index) return false;
    return *index >= frame.floor;
}

void TypeResolver::checkCaptureMode(const Capture& capture, const IrType& type) {
    switch (capture.mode) {
        case CaptureMode::SHARED:
        case CaptureMode::MUTABLE: break;
        case CaptureMode::MOVE: movedBindings.set(capture.source, capture.line); break;
        case CaptureMode::COPY: {
            // Only meaningful once the capability lattice is in scope - see
            // checkByValueTransfer for why.
            if (!table.conformsTo("Int", "Copy")) return;
            std::optional<std::string> name = conformanceName(type);
            if (!name) return;
            if (currentFuncTypeParams.contains(*name)) return;
            if (table.conformsTo(*name, "Copy")) return;
            std::vector<std::string> fixes;
            fixes.push_back("'[" + capture.source + ".&]'");
            if (table.conformsTo(*name, "Clone")) fixes.push_back("'[" + capture.source + ".clone()]'");
            fixes.push_back("'[take " + capture.source + "]'");
            errors.push_back("line " + str(capture.line) + ": '" + capture.source + "' cannot be captured by copy - '" + *name +
                             "' is not Copy; write one of " + join(fixes, ", "));
            break;
        }
        case CaptureMode::CLONE: {
            if (!table.conformsTo("Int", "Copy")) return;
            std::optional<std::string> name = cloneConformanceName(type);
            if (!name) return;
            if (currentFuncTypeParams.contains(*name)) return;
            if (table.conformsTo(*name, "Clone")) return;
            errors.push_back("line " + str(capture.line) + ": '" + capture.source + "' cannot be captured by clone - '" + *name + "' is not Clone; write '[" +
                             capture.source + ".&]' to reference it, or '[take " + capture.source + "]' to move it");
            break;
        }
    }
}

void TypeResolver::checkNotMoved(const std::string& name, int32_t line) {
    const int32_t* movedAt = movedBindings.get(name);
    if (!movedAt) return;
    // `[take s] { … s … }` - inside the closure, `s` is the closure's own
    // binding, not the one the move emptied. Only the outer name is stale.
    if (isBoundInsideCurrentLambda(name)) return;
    errors.push_back("line " + str(line) + ": use of taken value '" + name + "' - its ownership transferred at line " + str(*movedAt) + "; use '" + name +
                     ".clone()' instead when both owners need a value");
}

std::optional<std::string> TypeResolver::ownedPlaceSpelling(const Expr& value) {
    switch (value.kind()) {
        case ExprKind::Identifier: {
            const std::string& name = cast<ExprIdentifier>(value).name;
            return table.lookupVariable(name) ? std::optional<std::string>(name) : std::nullopt;
        }
        // A member the target's pack does not store is a computed property:
        // each read makes a new value, which is a temporary, not a place.
        case ExprKind::Member: {
            const ExprMember& member = cast<ExprMember>(value);
            if (isComputedMember(member)) return std::nullopt;
            std::optional<std::string> base = ownedPlaceSpelling(member.target);
            if (!base) return std::nullopt;
            return *base + "." + member.name;
        }
        case ExprKind::Index: {
            std::optional<std::string> base = ownedPlaceSpelling(cast<ExprIndex>(value).target);
            if (!base) return std::nullopt;
            return *base + "[…]";
        }
        case ExprKind::Grouping: return ownedPlaceSpelling(cast<ExprGrouping>(value).expr);
        // What a call lends is owned where it came from, as a place's value is.
        case ExprKind::Call:
        case ExprKind::MethodCall:
        case ExprKind::Cast: return lentBorrow(value) ? std::optional<std::string>(lentSpelling(value)) : std::nullopt;
        default: return std::nullopt;
    }
}

const TypeRefReference* TypeResolver::lentBorrow(const Expr& value) {
    switch (value.kind()) {
        case ExprKind::Grouping: return lentBorrow(cast<ExprGrouping>(value).expr);
        case ExprKind::Call: {
            const FunctionSymbol* func = table.lookupFunction(cast<ExprCall>(value).callee);
            return func ? as<TypeRefReference>(func->returnTypeRef) : nullptr;
        }
        // The member the call resolved to, when it has; until then, the one
        // the receiver's declared type names.
        case ExprKind::MethodCall: {
            auto found = lentResults.find(nodeId(value));
            if (found != lentResults.end()) return as<TypeRefReference>(found->second);
            const ExprMethodCall& call = cast<ExprMethodCall>(value);
            return as<TypeRefReference>(memberReturnRef(call.target, call.name, call.args));
        }
        case ExprKind::Cast: {
            const ExprCast& c = cast<ExprCast>(value);
            return c.kind == CastKind::STATIC ? as<TypeRefReference>(c.targetType) : nullptr;
        }
        default: return nullptr;
    }
}

Expr TypeResolver::lendingRoot(const Expr& target) {
    switch (target.kind()) {
        case ExprKind::Member: return lendingRoot(cast<ExprMember>(target).target);
        case ExprKind::Index: return lendingRoot(cast<ExprIndex>(target).target);
        case ExprKind::Grouping: return lendingRoot(cast<ExprGrouping>(target).expr);
        case ExprKind::Call:
        case ExprKind::MethodCall:
        case ExprKind::Cast: return lentBorrow(target) ? target : Expr{};
        default: return Expr{};
    }
}

namespace {

/** [type] as its declarations spell it: `Storage<WorldPartition>`, not the module-qualified name. */
std::string unqualified(const TypeRef& type) {
    std::string text = toString(type);
    std::string out;
    std::string word;
    auto flush = [&] {
        out += substringAfterLast(word, "__");
        word.clear();
    };
    for (char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') {
            word += c;
        } else {
            flush();
            out += c;
        }
    }
    flush();
    return out;
}

/** `view()`, `slotOf<Int>()`, `find(…)`: the call as written, arguments elided. */
std::string callSpelling(const ExprCall& call) {
    std::string out = substringAfterLast(call.callee, "__");
    if (!call.typeArgs.empty()) {
        std::vector<std::string> args;
        for (const TypeRef& arg : call.typeArgs) args.push_back(unqualified(arg));
        out += "<" + join(args, ", ") + ">";
    }
    return out + (call.args.empty() ? "()" : "(…)");
}

}  // namespace

std::string TypeResolver::lentSpelling(const Expr& value) {
    // An `inline func` reaches here as what it expands to; the call written is what to name.
    if (const ExprCall* written = table.semanticFacts.foldedCall(value)) return callSpelling(*written);
    auto base = [&](const Expr& owner) {
        if (lentBorrow(owner)) return lentSpelling(owner);
        std::optional<std::string> place = ownedPlaceSpelling(owner);
        return place ? *place : std::string("…");
    };
    switch (value.kind()) {
        case ExprKind::Grouping: return lentSpelling(cast<ExprGrouping>(value).expr);
        case ExprKind::Call: return callSpelling(cast<ExprCall>(value));
        case ExprKind::MethodCall: {
            const ExprMethodCall& call = cast<ExprMethodCall>(value);
            return base(call.target) + "." + call.name + (call.args.empty() ? "()" : "(…)");
        }
        case ExprKind::Cast: {
            const ExprCast& c = cast<ExprCast>(value);
            // Parenthesised, so a member read or `.clone()` after it reads right.
            return "(" + base(c.expr) + " as " + toString(c.targetType) + ")";
        }
        default: return "…";
    }
}

std::string TypeResolver::lentTypeSpelling(const Expr& lender) {
    const TypeRefReference* lent = lentBorrow(lender);
    TypeRef inner = lent->inner;
    Expr value = lender;
    while (const ExprGrouping* grouping = as<ExprGrouping>(value)) value = grouping->expr;
    if (const ExprCall* call = as<ExprCall>(value)) {
        const FunctionSymbol* func = table.lookupFunction(call->callee);
        const std::vector<TypeRef>& args = !call->typeArgs.empty() || !call->inferredTypeArgs ? call->typeArgs : *call->inferredTypeArgs;
        if (func && !func->typeParams.empty() && args.size() == func->typeParams.size()) {
            Bindings bound;
            for (size_t i = 0; i < args.size(); i++) bound.set(func->typeParams[i], {args[i]});
            inner = substituteTypeParams(inner, bound);
        }
    }
    return unqualified(inner) + (lent->kind == RefKind::MUTABLE ? "!" : "&");
}

IrType TypeResolver::storedPlaceType(const Expr& value) {
    switch (value.kind()) {
        case ExprKind::Identifier: {
            const VariableSymbol* variable = table.lookupVariable(cast<ExprIdentifier>(value).name);
            return variable ? variable->type : IrType{};
        }
        case ExprKind::Member: {
            const ExprMember& member = cast<ExprMember>(value);
            const IrTypeNamed* named = irAs<IrTypeNamed>(storedPlaceType(member.target));
            const StructType* structType = named ? table.lookupStruct(named->name) : nullptr;
            if (!structType) return IrType{};
            for (const StructField& field : structType->fields) {
                if (field.name == member.name) return field.type;
            }
            return IrType{};
        }
        case ExprKind::Index: {
            const IrTypeArray* array = irAs<IrTypeArray>(storedPlaceType(cast<ExprIndex>(value).target));
            return array ? array->element : IrType{};
        }
        case ExprKind::Grouping: return storedPlaceType(cast<ExprGrouping>(value).expr);
        default: return IrType{};
    }
}

bool TypeResolver::isComputedMember(const ExprMember& member) {
    const IrTypeNamed* target = irAs<IrTypeNamed>(storedPlaceType(member.target));
    if (!target) return false;
    const StructType* pack = table.lookupStruct(target->name);
    if (!pack) return table.lookupSpec(target->name) != nullptr;
    return std::none_of(pack->fields.begin(), pack->fields.end(), [&](const StructField& f) { return f.name == member.name; });
}

std::string TypeResolver::borrowSpelling(const Expr& value) {
    switch (value.kind()) {
        case ExprKind::Identifier: return cast<ExprIdentifier>(value).name;
        case ExprKind::Member: {
            const ExprMember& member = cast<ExprMember>(value);
            return borrowSpelling(member.target) + "." + member.name;
        }
        case ExprKind::Index: {
            const ExprIndex& index = cast<ExprIndex>(value);
            std::string shownIndex = "…";
            if (const ExprIdentifier* id = as<ExprIdentifier>(index.index)) {
                shownIndex = id->name;
            } else if (const ExprIntLiteral* literal = as<ExprIntLiteral>(index.index)) {
                shownIndex = str(literal->value);
            }
            return borrowSpelling(index.target) + "[" + shownIndex + "]";
        }
        case ExprKind::Grouping: return borrowSpelling(cast<ExprGrouping>(value).expr);
        default: return "…";
    }
}

bool TypeResolver::rootIsBorrowed(const std::string& spelling) {
    std::string root = substringBefore(substringBefore(spelling, "."), "[");
    const VariableSymbol* variable = table.lookupVariable(root);
    if (!variable) return false;
    return borrowedNames.contains(root) || variable->sharedBorrow;
}

}  // namespace azora
