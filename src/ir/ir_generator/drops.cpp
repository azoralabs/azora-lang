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
// as the type `d` describes; 0 destroys nothing. A generic function knows its
// type parameters' descriptors the way it knows their witnesses: each is a
// hidden parameter its callers fill.
#include "ir/ir_generator.h"

#include "frontend/ast_util.h"
#include "ir/mangling.h"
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

/**
 * The type parameters each function of [program] lowered here takes a drop
 * descriptor for: all of a generic function's but a const one and a
 * heterogeneous pack's. An inline function or a runtime placeholder is never
 * lowered, so it takes none.
 */
void IrGenerator::initDropParams(const Program& program) {
    functionDropParams.clear();
    for (const TopLevel& item : program.items) {
        const TopLevelFunc* func = as<TopLevelFunc>(item);
        if (!func) continue;
        const FuncDecl& decl = func->decl;
        if (decl.isInline || (program.injectedNames.contains(decl.name) && Intrinsics::isRuntime(decl.name))) continue;
        std::vector<std::string> params;
        for (const std::string& tp : decl.typeParams) {
            if (!decl.constParams.contains(tp) && (!decl.variadicParam || *decl.variadicParam != tp)) params.push_back(tp);
        }
        if (!params.empty()) functionDropParams[decl.name] = params;
    }
}

/** How `__witness_drop` destroys a value of [type]. */
IrGenerator::DropKind IrGenerator::dropKind(const IrType& type) {
    const IrTypeNullable* nullable = irAs<IrTypeNullable>(type);
    IrType inner = nullable ? nullable->inner : type;
    // A 16-byte integer, a Quad or a vector crosses an erased slot in a heap cell of its own.
    if (const IrTypeInteger* integer = irAs<IrTypeInteger>(inner)) return integer->bits > 64 && !nullable ? DropKind::Cell : DropKind::None;
    if (irIs<IrTypeQuad>(inner) || irIs<IrTypeVector>(inner)) return nullable ? DropKind::None : DropKind::Cell;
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
 * What a drop field or a drop parameter gets for the type argument written as
 * [written]: the enclosing code's own descriptor for one of its type
 * parameters, else the concrete type's; 0 where neither is known.
 */
IrExpr IrGenerator::dropOf(const TypeRef& written) {
    TypeRef ref = written ? stripRef(written) : TypeRef{};
    if (!ref || isHole(ref)) return make(arena, IrExprIntLiteral{0, IrTypes::intType()});
    const TypeRefNamed* n = as<TypeRefNamed>(ref);
    if (n && n->args.empty() && (scopeTypeParams.contains(n->name) || currentGenericTypeParams.contains(n->name))) {
        const IrExpr* source = dropSources.get(n->name);
        return source ? *source : make(arena, IrExprIntLiteral{0, IrTypes::intType()});
    }
    return dropDescriptor(resolveType(ref, currentGenericTypeParams));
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
        names.push_back(OwnershipCleanup::dropField(param));
        values.push_back(dropOf(at < args.size() ? args[at] : TypeRef{}));
    }
}

/**
 * The type arguments a construction of [pack] gives it, read off the declared
 * types of the arguments [supplied] for its fields [fieldNames] (in field
 * order): what generic code builds from its own values the resolver leaves
 * uninferred. One no argument names is empty; none at all when nothing does.
 */
std::optional<std::vector<TypeRef>> IrGenerator::builtTypeArgs(const std::string& pack, const std::vector<std::string>& fieldNames,
                                                              const std::vector<Expr>& supplied) {
    auto pp = packTypeParams.find(pack);
    auto fields = packFieldRefs.find(pack);
    if (pp == packTypeParams.end() || fields == packFieldRefs.end()) return std::nullopt;
    std::vector<TypeRef> args;
    bool any = false;
    for (const std::string& param : pp->second) {
        TypeRef found;
        for (size_t i = 0; i < fieldNames.size() && i < supplied.size() && !found; i++) {
            const TypeRef* declared = fields->second.get(fieldNames[i]);
            const Expr& value = is<ExprNamedArg>(supplied[i]) ? cast<ExprNamedArg>(supplied[i]).value : supplied[i];
            if (!declared || !value) continue;
            if (TypeRef actual = declaredRefOf(value)) found = bindingIn(*declared, actual, param);
        }
        any = any || (bool)found;
        args.push_back(found);
    }
    if (!any) return std::nullopt;
    return args;
}

/**
 * The drop descriptors a call to generic [callee] passes after its witnesses,
 * one per type parameter it takes one for, read off the type arguments the
 * call gives it ([typeParams] names them); 0 for one the caller cannot name.
 */
std::vector<IrExpr> IrGenerator::dropArgs(const std::string& callee, const ExprCall& callExpr, const std::vector<std::string>& typeParams,
                                          const std::vector<IrExpr>& arguments) {
    auto dropped = functionDropParams.find(callee);
    if (dropped == functionDropParams.end()) return {};
    const FuncDecl* decl = nullptr;
    if (auto it = functionDecls.find(callee); it != functionDecls.end()) decl = it->second;
    std::vector<IrExpr> out;
    for (const std::string& param : dropped->second) {
        if (TypeRef ref = calledTypeArg(decl, callExpr, typeParams, param)) {
            out.push_back(dropOf(ref));
        } else {
            IrType type = fixedArgumentType(decl, param, arguments);
            out.push_back(type ? dropDescriptor(type) : make(arena, IrExprIntLiteral{0, IrTypes::intType()}));
        }
    }
    return out;
}

/** The drop descriptors a literal built for [target] passes to its generic factory [factory]. */
std::vector<IrExpr> IrGenerator::factoryDropArgs(const std::string& factory, const IrTypeNamed& target) {
    auto dropped = functionDropParams.find(factory);
    if (dropped == functionDropParams.end()) return {};
    std::vector<std::string> params;
    if (auto it = functionDecls.find(factory); it != functionDecls.end()) params = it->second->typeParams;
    std::vector<TypeRef> expected;
    if (const TypeRefNamed* n = as<TypeRefNamed>(stripRef(expectedRef))) expected = n->args;
    std::vector<IrExpr> out;
    for (const std::string& param : dropped->second) {
        size_t at = (size_t)(std::find(params.begin(), params.end(), param) - params.begin());
        IrType concrete = at < target.args.size() ? target.args[at] : IrType{};
        if (concrete && !irIs<IrTypeAny>(concrete)) out.push_back(dropDescriptor(concrete));
        else out.push_back(dropOf(at < expected.size() ? expected[at] : TypeRef{}));
    }
    return out;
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

/**
 * What member call [call] returns: its declared result in its receiver's type
 * arguments, and in those its own type parameters take - written, else read
 * off what its arguments were declared as.
 */
TypeRef IrGenerator::memberCallRefOf(const ExprMethodCall& call) {
    TypeRef returned = memberRefOf(call.target, call.name);
    const TypeRefNamed* owner = as<TypeRefNamed>(stripRef(declaredRefOf(call.target)));
    if (!returned || !owner) return returned;
    std::optional<std::string> mangled = table.lookupMethod(owner->name, call.name);
    const FunctionSymbol* f = mangled ? table.lookupFunction(*mangled) : nullptr;
    if (!f) return returned;
    std::vector<std::string> packParams;
    if (auto pp = packTypeParams.find(owner->name); pp != packTypeParams.end()) packParams = pp->second;
    std::vector<std::string> own;
    for (const std::string& tp : f->typeParams) {
        if (std::find(packParams.begin(), packParams.end(), tp) == packParams.end()) own.push_back(tp);
    }
    // The receiver, when the symbol lists it, comes before the written arguments.
    size_t offset = f->paramTypeRefs.size() >= call.args.size() ? f->paramTypeRefs.size() - call.args.size() : 0;
    OrderedMap<std::string, TypeRef> by;
    for (size_t k = 0; k < own.size(); k++) {
        TypeRef found = k < call.typeArgs.size() && !isHole(call.typeArgs[k]) ? call.typeArgs[k] : TypeRef{};
        for (size_t i = 0; i < call.args.size() && offset + i < f->paramTypeRefs.size() && !found; i++) {
            const Expr& arg = is<ExprNamedArg>(call.args[i]) ? cast<ExprNamedArg>(call.args[i]).value : call.args[i];
            if (TypeRef declared = declaredRefOf(arg)) found = bindingIn(f->paramTypeRefs[offset + i], declared, own[k]);
        }
        if (found) by.set(own[k], found);
    }
    return by.empty() ? returned : substituteTypeParams(returned, by);
}

/**
 * A binding [binding] of [type], declared with or assigned the pack a member
 * call ([initializer]) handed back: a member generic over its own type
 * parameters takes no descriptors for them, so the pack may have been built
 * not knowing its type arguments - but this call names them, and its drop
 * fields are written right after it. A function takes its descriptors from its
 * caller, so what it returns needs none. One the call returns borrowed is
 * left alone.
 */
void IrGenerator::stampDrops(const std::string& binding, const IrType& type, const Expr& initializer) {
    Expr value = initializer;
    while (const ExprGrouping* g = as<ExprGrouping>(value)) value = g->expr;
    const ExprMethodCall* m = as<ExprMethodCall>(value);
    if (!m) return;
    TypeRef ref = memberCallRefOf(*m);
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
        IrExpr descriptor = dropOf(built->args[at]);
        const IrExprIntLiteral* known = as<IrExprIntLiteral>(descriptor);
        if (known && known->value == 0) continue;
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
 * For each of generic function [func]'s parameters ([symbol]'s), the type
 * parameter it holds a value of by value when [drops] reads that one's
 * descriptor off a hidden parameter, or "".
 */
std::vector<std::string> IrGenerator::heldTypeParams(const FuncDecl& func, const FunctionSymbol& symbol, const OrderedMap<std::string, IrExpr>& drops) {
    std::vector<std::string> held(symbol.params.size());
    bool any = false;
    for (size_t i = 0; i < symbol.params.size(); i++) {
        for (const Param& p : func.params) {
            if (p.name != symbol.params[i].first || p.modifier != ParamModifier::NONE || p.variadic) continue;
            const TypeRefNamed* n = as<TypeRefNamed>(p.type);
            const IrExpr* source = n && n->args.empty() ? drops.get(n->name) : nullptr;
            if (source && is<IrExprVar>(*source)) {
                held[i] = n->name;
                any = true;
            }
        }
    }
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
