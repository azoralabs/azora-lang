// IrGenerator: drop descriptors - how generic code destroys a `T` it lets go of.
//
// Erased code cannot name the type of the value it destroys. A generic pack
// that stores a type parameter itself (`T`, the slots of a `T^` or an
// `Array<T>`) therefore carries one hidden `Int` per such parameter in its IR
// layout (OwnershipCleanup::dropField), filled where the pack is built: one
// more than the type argument's witness descriptor, or 0 where the building
// code does not know it. The language never sees the field, so derived
// equality, hashing and reflection do not either. When generic code overwrites
// what such a field holds, `__witness_drop(d, value)` destroys the old value
// as the type `d` describes; 0 destroys nothing.
#include "ir/ir_generator.h"

#include "frontend/ast_util.h"
#include "ir/ownership_cleanup.h"
#include "semantic/program_passes.h"

#include <algorithm>

namespace azora {

/** The type parameters [pack] stores itself, in declaration order: those its IR layout gives a drop field. */
std::vector<std::string> IrGenerator::droppedParams(const TopLevelPack& pack) {
    std::vector<std::string> stored;
    if (pack.isBridge || pack.isUnion || pack.typeParams.empty()) return stored;
    for (const PackField& f : pack.fields) {
        // A borrow owns nothing.
        if (is<TypeRefReference>(f.type)) continue;
        std::optional<size_t> param = OwnershipCleanup::storedParameter(IrTypes::resolve(arena, f.type), pack.typeParams);
        if (param) stored.push_back(pack.typeParams[*param]);
    }
    std::vector<std::string> out;
    for (const std::string& tp : pack.typeParams) {
        if (std::find(stored.begin(), stored.end(), tp) != stored.end()) out.push_back(tp);
    }
    return out;
}

/** How `__witness_drop` destroys a value of [type]. */
IrGenerator::DropKind IrGenerator::dropKind(const IrType& type) {
    const IrTypeNullable* nullable = irAs<IrTypeNullable>(type);
    IrType inner = nullable ? nullable->inner : type;
    // A 16-byte integer crosses an erased slot in a heap cell of its own.
    if (const IrTypeInteger* integer = irAs<IrTypeInteger>(inner)) return integer->bits > 64 && !nullable ? DropKind::Cell : DropKind::None;
    if (irIs<IrTypeQuad>(inner)) return nullable ? DropKind::None : DropKind::Cell;
    if (irIs<IrTypeArray>(inner)) return DropKind::Purge;
    if (const IrTypeFunction* function = irAs<IrTypeFunction>(inner)) return function->isForeign ? DropKind::None : DropKind::Purge;
    if (const IrTypeNamed* named = irAs<IrTypeNamed>(inner)) {
        const StructType* s = table.lookupStruct(named->name);
        if (s && !s->isBridge && !s->isUnion && !table.lookupEnum(named->name) && !table.lookupFail(named->name)) return DropKind::Purge;
    }
    return DropKind::None;
}

/** Whether [type] mentions a type the code here cannot name: `Any`, or one of its own type parameters. */
bool IrGenerator::dropUnknown(const IrType& type) {
    switch (type.kind()) {
        case IrTypeKind::Any:
            return true;
        case IrTypeKind::Named: {
            const IrTypeNamed& n = irCast<IrTypeNamed>(type);
            if (n.args.empty() && (currentGenericTypeParams.contains(n.name) || scopeTypeParams.contains(n.name))) return true;
            for (const IrType& arg : n.args) {
                if (dropUnknown(arg)) return true;
            }
            return false;
        }
        case IrTypeKind::Nullable:
            return dropUnknown(irCast<IrTypeNullable>(type).inner);
        case IrTypeKind::Array:
            return dropUnknown(irCast<IrTypeArray>(type).element);
        case IrTypeKind::Pointer:
            return dropUnknown(irCast<IrTypePointer>(type).inner);
        case IrTypeKind::Tuple:
            for (const IrType& element : irCast<IrTypeTuple>(type).elements) {
                if (dropUnknown(element)) return true;
            }
            return false;
        case IrTypeKind::Function: {
            const IrTypeFunction& f = irCast<IrTypeFunction>(type);
            for (const IrType& p : f.params) {
                if (dropUnknown(p)) return true;
            }
            return dropUnknown(f.ret);
        }
        default:
            return false;
    }
}

/**
 * What a drop field holds for type argument [type]: the enclosing code's own
 * descriptor for one of its type parameters it has one for, the concrete
 * type's descriptor plus one, or 0 - unknown, or nothing to destroy.
 */
IrExpr IrGenerator::dropDescriptor(const IrType& type) {
    if (const IrTypeNamed* n = irAs<IrTypeNamed>(type); n && n->args.empty()) {
        if (const IrExpr* source = dropSources.get(n->name)) return *source;
    }
    if (dropUnknown(type) || dropKind(type) == DropKind::None) return make(arena, IrExprIntLiteral{0, IrTypes::intType()});
    IrExpr id = descriptorOf(type, {Witnesses::DROP}, "", 0);
    witnessDispatchers.add("__witness_drop");
    return make(arena, IrExprIntLiteral{cast<IrExprIntLiteral>(id).value + 1, IrTypes::intType()});
}

/**
 * A construction of [pack] given its drop fields: [names] and [values] gain
 * one each, read off the type arguments the construction wrote, else those of
 * the type it is expected to build, else those it was inferred to have.
 */
void IrGenerator::appendDrops(const std::string& pack, std::vector<std::string>& names, std::vector<IrExpr>& values,
                              const std::vector<TypeRef>& written, const std::optional<std::vector<TypeRef>>& inferred /*= std::nullopt*/) {
    auto dropped = packDropParams.find(pack);
    if (dropped == packDropParams.end()) return;
    std::vector<std::string> params;
    if (auto pp = packTypeParams.find(pack); pp != packTypeParams.end()) params = pp->second;
    std::vector<TypeRef> args = written;
    if (args.empty()) {
        if (const TypeRefNamed* n = as<TypeRefNamed>(stripRef(expectedRef)); n && n->name == pack) args = n->args;
    }
    if (args.empty() && inferred) args = *inferred;
    for (const std::string& param : dropped->second) {
        size_t at = (size_t)(std::find(params.begin(), params.end(), param) - params.begin());
        TypeRef ref = at < args.size() ? stripRef(args[at]) : TypeRef{};
        IrExpr value = make(arena, IrExprIntLiteral{0, IrTypes::intType()});
        if (ref && !isHole(ref)) {
            const TypeRefNamed* n = as<TypeRefNamed>(ref);
            if (n && n->args.empty() && (scopeTypeParams.contains(n->name) || currentGenericTypeParams.contains(n->name))) {
                if (const IrExpr* source = dropSources.get(n->name)) value = *source;
            } else {
                value = dropDescriptor(resolveType(ref, currentGenericTypeParams));
            }
        }
        names.push_back(OwnershipCleanup::dropField(param));
        values.push_back(value);
    }
}

/**
 * Where the code of [func], generic over [typeParams], reads their drop
 * descriptors: [sources] (a member's receiver), else a parameter holding a pack
 * that stores one.
 */
OrderedMap<std::string, IrExpr> IrGenerator::dropSourcesOf(const FuncDecl& func, const std::vector<std::string>& typeParams,
                                                           OrderedMap<std::string, IrExpr> sources) {
    std::vector<const Param*> carriers;
    if (func.extensionReceiver) carriers.push_back(&*func.extensionReceiver);
    for (const Param& p : func.params) carriers.push_back(&p);
    for (const Param* param : carriers) {
        const TypeRefNamed* namedRef = as<TypeRefNamed>(stripRef(param->type));
        if (!namedRef) continue;
        auto dropped = packDropParams.find(namedRef->name);
        if (dropped == packDropParams.end()) continue;
        std::vector<std::string> packParams;
        if (auto pp = packTypeParams.find(namedRef->name); pp != packTypeParams.end()) packParams = pp->second;
        for (const std::string& packParam : dropped->second) {
            size_t at = (size_t)(std::find(packParams.begin(), packParams.end(), packParam) - packParams.begin());
            if (at >= namedRef->args.size()) continue;
            const TypeRefNamed* arg = as<TypeRefNamed>(namedRef->args[at]);
            if (!arg || !arg->args.empty() || sources.contains(arg->name)) continue;
            if (std::find(typeParams.begin(), typeParams.end(), arg->name) == typeParams.end()) continue;
            IrExpr holder = var(resolveName(param->name), named(namedRef->name));
            sources.set(arg->name, make(arena, IrExprMember{holder, OwnershipCleanup::dropField(packParam), IrTypes::intType()}));
        }
    }
    return sources;
}

/** The drop descriptors a member of [typeName] reads off its receiver [receiver]. */
OrderedMap<std::string, IrExpr> IrGenerator::receiverDropSources(const std::string& typeName, const IrExpr& receiver) {
    OrderedMap<std::string, IrExpr> sources;
    auto dropped = packDropParams.find(typeName);
    if (dropped == packDropParams.end()) return sources;
    for (const std::string& param : dropped->second) {
        sources.set(param, make(arena, IrExprMember{receiver, OwnershipCleanup::dropField(param), IrTypes::intType()}));
    }
    return sources;
}

/** What a call to a function returns, in the type arguments it was written or inferred with. */
TypeRef IrGenerator::calledRefOf(const ExprCall& callExpr) {
    const FuncDecl* decl = nullptr;
    if (auto it = functionDecls.find(callExpr.callee); it != functionDecls.end()) decl = it->second;
    if (!decl) {
        if (const FunctionSymbol* f = table.lookupFunction(callExpr.callee)) {
            if (auto it = functionDecls.find(f->name); it != functionDecls.end()) decl = it->second;
        }
    }
    if (!decl || !decl->returnType.ref) return TypeRef{};
    if (decl->typeParams.empty()) return decl->returnType.ref;
    const std::vector<TypeRef>& args = callExpr.typeArgs.empty() && callExpr.inferredTypeArgs ? *callExpr.inferredTypeArgs : callExpr.typeArgs;
    if (args.size() != decl->typeParams.size()) return TypeRef{};
    OrderedMap<std::string, TypeRef> by;
    for (size_t i = 0; i < args.size(); i++) {
        if (!args[i] || isHole(args[i])) return TypeRef{};
        by.set(decl->typeParams[i], args[i]);
    }
    return substituteTypeParams(decl->returnType.ref, by);
}

/**
 * A binding [binding] of [type], declared with or assigned the pack a call
 * ([initializer]) handed back: the code that built it may not have known its
 * type arguments - generic code - but this call names them, so its drop
 * fields are written right after it. One the call returns borrowed is left
 * alone.
 */
void IrGenerator::stampDrops(const std::string& binding, const IrType& type, const Expr& initializer) {
    Expr value = initializer;
    while (const ExprGrouping* g = as<ExprGrouping>(value)) value = g->expr;
    TypeRef ref;
    if (const ExprCall* c = as<ExprCall>(value)) {
        // A construction fills them itself.
        if (!c->receiver && packTypeParams.count(c->callee)) return;
        if (!c->receiver) ref = calledRefOf(*c);
    } else if (const ExprMethodCall* m = as<ExprMethodCall>(value)) {
        ref = memberRefOf(m->target, m->name);
    }
    const TypeRefNamed* built = as<TypeRefNamed>(ref);
    const IrTypeNamed* holder = irAs<IrTypeNamed>(type);
    if (!built || !holder || holder->name != built->name) return;
    auto dropped = packDropParams.find(built->name);
    if (dropped == packDropParams.end()) return;
    std::vector<std::string> params;
    if (auto pp = packTypeParams.find(built->name); pp != packTypeParams.end()) params = pp->second;
    if (built->args.size() != params.size()) return;
    for (const std::string& param : dropped->second) {
        size_t at = (size_t)(std::find(params.begin(), params.end(), param) - params.begin());
        TypeRef arg = stripRef(built->args[at]);
        if (!arg || isHole(arg)) continue;
        IrExpr descriptor;
        const TypeRefNamed* n = as<TypeRefNamed>(arg);
        if (n && n->args.empty() && (scopeTypeParams.contains(n->name) || currentGenericTypeParams.contains(n->name))) {
            if (const IrExpr* source = dropSources.get(n->name)) descriptor = *source;
        } else {
            descriptor = dropDescriptor(resolveType(arg, currentGenericTypeParams));
        }
        const IrExprIntLiteral* known = as<IrExprIntLiteral>(descriptor);
        if (!descriptor || (known && known->value == 0)) continue;
        pendingAfter.push_back(make(arena, IrStmtMemberAssign{var(binding, type), OwnershipCleanup::dropField(param), descriptor}));
    }
}

/** The type parameter of [typeName] a member's by-value result of type [ref] is a value of (`T` or `T?`), when the pack stores it. */
std::optional<std::string> IrGenerator::droppedResult(const std::string& typeName, const TypeRef& ref) {
    auto dropped = packDropParams.find(typeName);
    if (dropped == packDropParams.end() || !ref || is<TypeRefReference>(ref)) return std::nullopt;
    TypeRef held = ref;
    if (const TypeRefNullable* n = as<TypeRefNullable>(held)) held = n->inner;
    const TypeRefNamed* named = as<TypeRefNamed>(held);
    if (!named || !named->args.empty()) return std::nullopt;
    for (const std::string& param : dropped->second) {
        if (param == named->name) return param;
    }
    return std::nullopt;
}

/** For each of a member's parameters ([symbol]'s), the type parameter of [typeName] it holds a value of by value, or "". */
std::vector<std::string> IrGenerator::droppedArguments(const std::string& typeName, const FuncDecl& method, const FunctionSymbol& symbol) {
    std::vector<std::string> held(symbol.params.size());
    if (!packDropParams.count(typeName)) return held;
    for (size_t i = 0; i < symbol.params.size(); i++) {
        for (const Param& p : method.params) {
            if (p.name != symbol.params[i].first || p.modifier != ParamModifier::NONE) continue;
            if (std::optional<std::string> param = droppedResult(typeName, p.type); param && !is<TypeRefNullable>(p.type)) held[i] = *param;
        }
    }
    bool any = false;
    for (const std::string& h : held) any = any || !h.empty();
    return any ? held : std::vector<std::string>{};
}

/**
 * `__witness_drop(d, value)`: destroys [value], a `T` or a `T?`, as the type
 * drop descriptor [d] describes - frees it as the allocation it is, or the
 * heap cell a 16-byte value crosses in. 0, a type with nothing to destroy,
 * or null destroys nothing.
 */
IrTopLevel IrGenerator::dropDispatch() {
    IrExpr descriptor = var("__descriptor", IrTypes::intType());
    // A `T?` comes as it is: an absent one holds null, which destroys nothing.
    IrType optional = make(arena, IrTypeNullable{IrTypes::any()});
    IrExpr slot = var("__slot0", optional);
    std::vector<IrStmt> body;
    for (size_t id = 0; id < witnessTypes.size(); id++) {
        auto needs = witnessNeeds.find((int32_t)id);
        if (needs == witnessNeeds.end() || !needs->second.contains(Witnesses::DROP)) continue;
        const IrType& type = witnessTypes.entries[id].second;
        std::vector<IrStmt> branch;
        DropKind kind = dropKind(type);
        if (kind == DropKind::None) continue;
        if (kind == DropKind::Cell) {
            branch.push_back(make(arena, IrStmtExprStmt{call("__dropCell", {slot}, type)}));
        } else {
            std::string typed = "__typed" + std::to_string(id);
            branch.push_back(make(arena, IrStmtFinDecl{typed, type, slot}));
            branch.push_back(make(arena, IrStmtExprStmt{call("__purge", {var(typed, type)}, IrTypes::unit())}));
        }
        IrExpr same = make(arena, IrExprBinary{descriptor, IrBinaryOp::EQ, make(arena, IrExprIntLiteral{(int64_t)id + 1, IrTypes::intType()}),
                                               IrTypes::boolean()});
        body.push_back(make(arena, IrStmtIf{same, std::move(branch), std::nullopt}));
    }
    IrFunction function{"__witness_drop", {{"__descriptor", IrTypes::intType()}, {"__slot0", optional}}, IrTypes::unit(), std::move(body)};
    return make(arena, IrTopLevelFunc{std::move(function)});
}

}  // namespace azora
