// Which array parameters a function may read the elements of.
#include "ir/element_reads.h"

#include "base/failure.h"
#include "frontend/ast.h"

namespace azora {

namespace {

/** Members that read an array's length header and no element. */
bool isLengthMember(const std::string& name) {
    return name == "size" || name == "length" || name == "isEmpty" || name == "isNotEmpty";
}

bool isParam(const IrExpr& expr, const std::string& name) {
    const IrExprVar* var = as<IrExprVar>(expr);
    return var && var->name == name;
}

}  // namespace

ElementReads::ElementReads(const std::vector<const IrFunction*>& functions, OrderedMap<std::string, OrderedSet<int32_t>> given)
    : given(std::move(given)) {
    for (const IrFunction* fn : functions) byName[fn->name] = fn;
}

bool ElementReads::readsElements(const std::string& function, int32_t index) {
    if (const OrderedSet<int32_t>* set = given.get(function)) return set->contains(index);
    auto fn = byName.find(function);
    if (fn == byName.end()) return true;
    return readers(*fn->second).contains(index);
}

std::optional<OrderedSet<int32_t>> ElementReads::readersOf(const std::string& function) {
    if (const OrderedSet<int32_t>* set = given.get(function)) return *set;
    auto fn = byName.find(function);
    if (fn == byName.end()) return std::nullopt;
    return readers(*fn->second);
}

OrderedSet<int32_t> ElementReads::readers(const IrFunction& fn) {
    auto found = known.find(fn.name);
    if (found != known.end()) return found->second;
    if (!examining.insert(fn.name).second) {
        OrderedSet<int32_t> all;
        for (int32_t i = 0; i < (int32_t)fn.params.size(); i++) all.add(i);
        return all;
    }
    try {
        OrderedSet<int32_t> result;
        for (int32_t i = 0; i < (int32_t)fn.params.size(); i++) {
            bool any = false;
            for (const IrStmt& stmt : fn.body) {
                if (reads(stmt, fn.params[(size_t)i].first)) {
                    any = true;
                    break;
                }
            }
            if (any) result.add(i);
        }
        known[fn.name] = result;
        examining.erase(fn.name);
        return result;
    } catch (...) {
        examining.erase(fn.name);
        throw;
    }
}

bool ElementReads::readsAny(const std::vector<IrStmt>* stmts, const std::string& name) {
    if (!stmts) return false;
    for (const IrStmt& stmt : *stmts) {
        if (reads(stmt, name)) return true;
    }
    return false;
}

bool ElementReads::reads(const IrStmt& stmt, const std::string& name) {
    switch (stmt.kind()) {
    case IrStmtKind::VarDecl: return reads(cast<IrStmtVarDecl>(stmt).initializer, name);
    case IrStmtKind::FinDecl: return reads(cast<IrStmtFinDecl>(stmt).initializer, name);
    case IrStmtKind::LetDecl: return reads(cast<IrStmtLetDecl>(stmt).initializer, name);
    case IrStmtKind::Assignment: {
        const IrStmtAssignment& s = cast<IrStmtAssignment>(stmt);
        return s.name == name || reads(s.value, name);
    }
    case IrStmtKind::Exchange: {
        const IrStmtExchange& s = cast<IrStmtExchange>(stmt);
        return reads(s.left, name) || reads(s.right, name);
    }
    case IrStmtKind::IndexAssign: {
        const IrStmtIndexAssign& s = cast<IrStmtIndexAssign>(stmt);
        return reads(s.target, name) || reads(s.index, name) || reads(s.value, name);
    }
    case IrStmtKind::MemberAssign: {
        const IrStmtMemberAssign& s = cast<IrStmtMemberAssign>(stmt);
        return reads(s.target, name) || reads(s.value, name);
    }
    case IrStmtKind::Return: {
        const IrStmtReturn& s = cast<IrStmtReturn>(stmt);
        return s.value ? reads(s.value, name) : false;
    }
    case IrStmtKind::ExprStmt: return reads(cast<IrStmtExprStmt>(stmt).expr, name);
    case IrStmtKind::If: {
        const IrStmtIf& s = cast<IrStmtIf>(stmt);
        return reads(s.condition, name) || readsAny(&s.thenBranch, name) || readsAny(s.elseBranch ? &*s.elseBranch : nullptr, name);
    }
    case IrStmtKind::Scope: return readsAny(&cast<IrStmtScope>(stmt).body, name);
    case IrStmtKind::Assert: {
        const IrStmtAssert& s = cast<IrStmtAssert>(stmt);
        return reads(s.condition, name) || reads(s.message, name);
    }
    case IrStmtKind::Trace: {
        const IrStmtTrace& s = cast<IrStmtTrace>(stmt);
        return reads(s.level, name) || reads(s.message, name);
    }
    case IrStmtKind::While: {
        const IrStmtWhile& s = cast<IrStmtWhile>(stmt);
        return reads(s.condition, name) || readsAny(&s.body, name);
    }
    case IrStmtKind::For: {
        const IrStmtFor& s = cast<IrStmtFor>(stmt);
        return reads(s.start, name) || reads(s.end, name) || (s.step ? reads(s.step, name) : false) || readsAny(&s.body, name);
    }
    case IrStmtKind::ForEach: {
        const IrStmtForEach& s = cast<IrStmtForEach>(stmt);
        return reads(s.iterable, name) || readsAny(&s.body, name);
    }
    case IrStmtKind::Loop: return readsAny(&cast<IrStmtLoop>(stmt).body, name);
    case IrStmtKind::When: {
        const IrStmtWhen& s = cast<IrStmtWhen>(stmt);
        if (reads(s.scrutinee, name)) return true;
        for (const IrWhenBranch& branch : s.branches) {
            for (const IrExpr& pattern : branch.patterns) {
                if (reads(pattern, name)) return true;
            }
            if (readsAny(&branch.body, name)) return true;
        }
        return readsAny(s.elseBranch ? &*s.elseBranch : nullptr, name);
    }
    case IrStmtKind::Throw: return reads(cast<IrStmtThrow>(stmt).value, name);
    case IrStmtKind::Try: {
        const IrStmtTry& s = cast<IrStmtTry>(stmt);
        return readsAny(&s.body, name) || readsAny(s.catchBody ? &*s.catchBody : nullptr, name);
    }
    case IrStmtKind::Defer: return readsAny(&cast<IrStmtDefer>(stmt).body, name);
    case IrStmtKind::Effect: {
        const IrStmtEffect& s = cast<IrStmtEffect>(stmt);
        return (s.condition ? reads(s.condition, name) : false) || readsAny(&s.body, name);
    }
    case IrStmtKind::Yield: return reads(cast<IrStmtYield>(stmt).value, name);
    case IrStmtKind::Break:
    case IrStmtKind::Continue: return false;
    case IrStmtKind::None: break;
    }
    AZORA_UNREACHABLE();
}

bool ElementReads::reads(const IrExpr& expr, const std::string& name) {
    switch (expr.kind()) {
    // Any use not recognised below is a read.
    case IrExprKind::Var: return cast<IrExprVar>(expr).name == name;
    case IrExprKind::Member: {
        const IrExprMember& e = cast<IrExprMember>(expr);
        if (isParam(e.target, name) && isLengthMember(e.name)) return false;
        return reads(e.target, name);
    }
    case IrExprKind::Call: {
        const IrExprCall& e = cast<IrExprCall>(expr);
        if (e.receiver && reads(e.receiver, name)) return true;
        for (size_t i = 0; i < e.args.size(); i++) {
            const IrExpr& arg = e.args[i];
            // Passed on whole to a direct call: as much as that parameter reads.
            bool r = (!e.receiver && isParam(arg, name)) ? readsElements(e.name, (int32_t)i) : reads(arg, name);
            if (r) return true;
        }
        return false;
    }
    case IrExprKind::Unary: return reads(cast<IrExprUnary>(expr).operand, name);
    case IrExprKind::IncDec: return reads(IrExpr(cast<IrExprIncDec>(expr).target), name);
    case IrExprKind::Binary: {
        const IrExprBinary& e = cast<IrExprBinary>(expr);
        return reads(e.left, name) || reads(e.right, name);
    }
    case IrExprKind::ArrayLiteral:
        for (const IrExpr& e : cast<IrExprArrayLiteral>(expr).elements) {
            if (reads(e, name)) return true;
        }
        return false;
    case IrExprKind::MapLit:
        for (const auto& [k, v] : cast<IrExprMapLit>(expr).entries) {
            if (reads(k, name) || reads(v, name)) return true;
        }
        return false;
    case IrExprKind::SetLit:
        for (const IrExpr& e : cast<IrExprSetLit>(expr).elements) {
            if (reads(e, name)) return true;
        }
        return false;
    case IrExprKind::Index: {
        const IrExprIndex& e = cast<IrExprIndex>(expr);
        return reads(e.target, name) || reads(e.index, name);
    }
    case IrExprKind::MethodCall: {
        const IrExprMethodCall& e = cast<IrExprMethodCall>(expr);
        if (reads(e.target, name)) return true;
        for (const IrExpr& a : e.args) {
            if (reads(a, name)) return true;
        }
        return false;
    }
    case IrExprKind::StructCtor:
        for (const IrExpr& a : cast<IrExprStructCtor>(expr).args) {
            if (reads(a, name)) return true;
        }
        return false;
    case IrExprKind::StringTemplate:
        for (const IrTemplatePart& part : cast<IrExprStringTemplate>(expr).parts) {
            if (!part.isLiteral && reads(part.expr, name)) return true;
        }
        return false;
    case IrExprKind::TupleLit:
        for (const IrExpr& e : cast<IrExprTupleLit>(expr).elements) {
            if (reads(e, name)) return true;
        }
        return false;
    case IrExprKind::VariantLit:
        for (const IrExpr& e : cast<IrExprVariantLit>(expr).elements) {
            if (reads(e, name)) return true;
        }
        return false;
    case IrExprKind::TupleAccess: return reads(cast<IrExprTupleAccess>(expr).target, name);
    case IrExprKind::CatchExpr: {
        const IrExprCatchExpr& e = cast<IrExprCatchExpr>(expr);
        return reads(e.expr, name) || reads(e.fallback, name);
    }
    case IrExprKind::IfExpr: {
        const IrExprIfExpr& e = cast<IrExprIfExpr>(expr);
        return reads(e.condition, name) || reads(e.thenExpr, name) || reads(e.elseExpr, name);
    }
    case IrExprKind::NumCast: return reads(cast<IrExprNumCast>(expr).value, name);
    case IrExprKind::EnumToString: return reads(cast<IrExprEnumToString>(expr).value, name);
    // A closure that mentions the array may read it whenever it runs.
    case IrExprKind::Lambda: {
        const IrExprLambda& e = cast<IrExprLambda>(expr);
        for (const IrStmt& s : e.body) {
            if (reads(s, name)) return true;
        }
        if (e.byRefCaptures.contains(name) || e.valueCaptures.contains(name)) return true;
        for (const auto& [_, init] : e.captureInitializers) {
            if (reads(init, name)) return true;
        }
        return false;
    }
    case IrExprKind::Await: return reads(cast<IrExprAwait>(expr).value, name);
    case IrExprKind::Spread: return reads(cast<IrExprSpread>(expr).array, name);
    case IrExprKind::IntLiteral:
    case IrExprKind::DoubleLiteral:
    case IrExprKind::StringLiteral:
    case IrExprKind::EnumLiteral:
    case IrExprKind::BoolLiteral:
    case IrExprKind::CharLiteral:
    case IrExprKind::UnitLiteral:
    case IrExprKind::SlotPattern: return false;
    case IrExprKind::None: break;
    }
    AZORA_UNREACHABLE();
}

}  // namespace azora
