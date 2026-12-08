// The effect checker.
//
// Runs after types are fully resolved (post-CTCE stabilization), because
// CTCE-generated functions carry effects too. In the current language (no
// effect system) it classifies functions: pure when they only call known pure
// functions and exchange no storage, impure otherwise, propagated until stable.
#include "semantic/effect_checker.h"

#include "base/ordered.h"

#include <unordered_set>

namespace azora {
namespace EffectChecker {

namespace {

using Calls = OrderedSet<std::string>;

struct Collector {
    bool exchangesStorage = false;

    Calls collectCalls(const std::vector<Stmt>& body) {
        exchangesStorage = false;
        Calls calls;
        for (const Stmt& stmt : body) collectCallsFromStmt(stmt, calls);
        return calls;
    }

    void stmts(const std::vector<Stmt>& body, Calls& calls) {
        for (const Stmt& s : body) collectCallsFromStmt(s, calls);
    }

    void exprs(const std::vector<Expr>& items, Calls& calls) {
        for (const Expr& e : items) collectCallsFromExpr(e, calls);
    }

    void collectCallsFromStmt(const Stmt& stmt, Calls& calls) {
        switch (stmt.kind()) {
            case StmtKind::None:
            case StmtKind::Import:
                break;
            case StmtKind::VarDecl: collectCallsFromExpr(cast<StmtVarDecl>(stmt).initializer, calls); break;
            case StmtKind::RemDecl: collectCallsFromExpr(cast<StmtRemDecl>(stmt).initializer, calls); break;
            case StmtKind::Effect: {
                const StmtEffect& s = cast<StmtEffect>(stmt);
                if (s.dependencies) exprs(*s.dependencies, calls);
                stmts(s.body, calls);
                break;
            }
            case StmtKind::UsingContext: {
                const StmtUsingContext& s = cast<StmtUsingContext>(stmt);
                exprs(s.values, calls);
                stmts(s.body, calls);
                break;
            }
            case StmtKind::FinDecl: collectCallsFromExpr(cast<StmtFinDecl>(stmt).initializer, calls); break;
            case StmtKind::Assignment: collectCallsFromExpr(cast<StmtAssignment>(stmt).value, calls); break;
            case StmtKind::Return: {
                const StmtReturn& s = cast<StmtReturn>(stmt);
                if (s.value) collectCallsFromExpr(s.value, calls);
                break;
            }
            case StmtKind::ExprStmt: collectCallsFromExpr(cast<StmtExprStmt>(stmt).expr, calls); break;
            case StmtKind::If: {
                const StmtIf& s = cast<StmtIf>(stmt);
                collectCallsFromExpr(s.condition, calls);
                stmts(s.thenBranch, calls);
                if (s.elseBranch) stmts(*s.elseBranch, calls);
                break;
            }
            case StmtKind::InlineIf: {
                const StmtInlineIf& s = cast<StmtInlineIf>(stmt);
                collectCallsFromExpr(s.condition, calls);
                stmts(s.thenBranch, calls);
                if (s.elseBranch) stmts(*s.elseBranch, calls);
                break;
            }
            case StmtKind::DeepInlineIf: {
                const StmtDeepInlineIf& s = cast<StmtDeepInlineIf>(stmt);
                collectCallsFromExpr(s.condition, calls);
                stmts(s.thenBranch, calls);
                if (s.elseBranch) stmts(*s.elseBranch, calls);
                break;
            }
            case StmtKind::DeepInlineBlock: stmts(cast<StmtDeepInlineBlock>(stmt).body, calls); break;
            case StmtKind::NoInline: collectCallsFromStmt(cast<StmtNoInline>(stmt).stmt, calls); break;
            case StmtKind::InlineBlock: stmts(cast<StmtInlineBlock>(stmt).body, calls); break;
            case StmtKind::InlineFor: {
                const StmtInlineFor& s = cast<StmtInlineFor>(stmt);
                collectCallsFromExpr(s.iterable, calls);
                stmts(s.body, calls);
                break;
            }
            case StmtKind::InlineFin: collectCallsFromExpr(cast<StmtInlineFin>(stmt).initializer, calls); break;
            case StmtKind::InlineLet: collectCallsFromExpr(cast<StmtInlineLet>(stmt).initializer, calls); break;
            case StmtKind::InlineVar: collectCallsFromExpr(cast<StmtInlineVar>(stmt).initializer, calls); break;
            case StmtKind::InlineAssignment: collectCallsFromExpr(cast<StmtInlineAssignment>(stmt).value, calls); break;
            case StmtKind::LetDecl: collectCallsFromExpr(cast<StmtLetDecl>(stmt).initializer, calls); break;
            case StmtKind::Scope: stmts(cast<StmtScope>(stmt).body, calls); break;
            case StmtKind::Assert: {
                const StmtAssert& s = cast<StmtAssert>(stmt);
                collectCallsFromExpr(s.condition, calls);
                collectCallsFromExpr(s.message, calls);
                break;
            }
            case StmtKind::Trace: {
                const StmtTrace& s = cast<StmtTrace>(stmt);
                if (s.level) collectCallsFromExpr(s.level, calls);
                collectCallsFromExpr(s.message, calls);
                break;
            }
            case StmtKind::InlineAssert: {
                const StmtInlineAssert& s = cast<StmtInlineAssert>(stmt);
                collectCallsFromExpr(s.condition, calls);
                collectCallsFromExpr(s.message, calls);
                break;
            }
            case StmtKind::InlineTrace: {
                const StmtInlineTrace& s = cast<StmtInlineTrace>(stmt);
                if (s.level) collectCallsFromExpr(s.level, calls);
                collectCallsFromExpr(s.message, calls);
                break;
            }
            case StmtKind::While: {
                const StmtWhile& s = cast<StmtWhile>(stmt);
                collectCallsFromExpr(s.condition, calls);
                stmts(s.body, calls);
                break;
            }
            case StmtKind::For: {
                const StmtFor& s = cast<StmtFor>(stmt);
                if (const ExprRange* range = as<ExprRange>(s.iterable)) {
                    collectCallsFromExpr(range->from, calls);
                    collectCallsFromExpr(range->to, calls);
                } else {
                    collectCallsFromExpr(s.iterable, calls);
                }
                if (s.step) collectCallsFromExpr(s.step, calls);
                stmts(s.body, calls);
                break;
            }
            case StmtKind::Loop: stmts(cast<StmtLoop>(stmt).body, calls); break;
            case StmtKind::Break:
            case StmtKind::Continue:
                break;
            case StmtKind::Exchange: {
                const StmtExchange& s = cast<StmtExchange>(stmt);
                exchangesStorage = true;
                collectCallsFromExpr(s.left, calls);
                collectCallsFromExpr(s.right, calls);
                break;
            }
            case StmtKind::IndexAssign: {
                const StmtIndexAssign& s = cast<StmtIndexAssign>(stmt);
                collectCallsFromExpr(s.target, calls);
                collectCallsFromExpr(s.index, calls);
                collectCallsFromExpr(s.value, calls);
                break;
            }
            case StmtKind::MemberAssign: {
                const StmtMemberAssign& s = cast<StmtMemberAssign>(stmt);
                collectCallsFromExpr(s.target, calls);
                collectCallsFromExpr(s.value, calls);
                break;
            }
            case StmtKind::DerefAssign: {
                const StmtDerefAssign& s = cast<StmtDerefAssign>(stmt);
                collectCallsFromExpr(s.target, calls);
                collectCallsFromExpr(s.value, calls);
                break;
            }
            case StmtKind::When: {
                const StmtWhen& s = cast<StmtWhen>(stmt);
                collectCallsFromExpr(s.scrutinee, calls);
                for (const WhenBranch& branch : s.branches) {
                    exprs(branch.patterns, calls);
                    stmts(branch.body, calls);
                }
                if (s.elseBranch) stmts(*s.elseBranch, calls);
                break;
            }
            case StmtKind::Throw: collectCallsFromExpr(cast<StmtThrow>(stmt).value, calls); break;
            case StmtKind::Panic: collectCallsFromExpr(cast<StmtPanic>(stmt).message, calls); break;
            case StmtKind::Yield: collectCallsFromExpr(cast<StmtYield>(stmt).value, calls); break;
            case StmtKind::Try: {
                const StmtTry& s = cast<StmtTry>(stmt);
                stmts(s.body, calls);
                if (s.catchBody) stmts(*s.catchBody, calls);
                break;
            }
            case StmtKind::Defer: stmts(cast<StmtDefer>(stmt).body, calls); break;
        }
    }

    void collectCallsFromExpr(const Expr& expr, Calls& calls) {
        switch (expr.kind()) {
            case ExprKind::None:
            case ExprKind::InferredMember:
                break;
            case ExprKind::MapEntryArg: {
                const ExprMapEntryArg& e = cast<ExprMapEntryArg>(expr);
                collectCallsFromExpr(e.key, calls);
                collectCallsFromExpr(e.value, calls);
                break;
            }
            case ExprKind::Call: {
                const ExprCall& e = cast<ExprCall>(expr);
                calls.add(e.callee);
                exprs(e.args, calls);
                break;
            }
            case ExprKind::Binary: {
                const ExprBinary& e = cast<ExprBinary>(expr);
                collectCallsFromExpr(e.left, calls);
                collectCallsFromExpr(e.right, calls);
                break;
            }
            case ExprKind::Unary: collectCallsFromExpr(cast<ExprUnary>(expr).operand, calls); break;
            case ExprKind::IncDec: collectCallsFromExpr(cast<ExprIncDec>(expr).target, calls); break;
            case ExprKind::Grouping: collectCallsFromExpr(cast<ExprGrouping>(expr).expr, calls); break;
            case ExprKind::Range: {
                const ExprRange& e = cast<ExprRange>(expr);
                collectCallsFromExpr(e.from, calls);
                collectCallsFromExpr(e.to, calls);
                break;
            }
            case ExprKind::ArrayLiteral: exprs(cast<ExprArrayLiteral>(expr).elements, calls); break;
            case ExprKind::SetLiteral: exprs(cast<ExprSetLiteral>(expr).elements, calls); break;
            case ExprKind::Index: {
                const ExprIndex& e = cast<ExprIndex>(expr);
                collectCallsFromExpr(e.target, calls);
                collectCallsFromExpr(e.index, calls);
                break;
            }
            case ExprKind::Member: collectCallsFromExpr(cast<ExprMember>(expr).target, calls); break;
            case ExprKind::MethodCall: {
                const ExprMethodCall& e = cast<ExprMethodCall>(expr);
                collectCallsFromExpr(e.target, calls);
                exprs(e.args, calls);
                break;
            }
            case ExprKind::StringTemplate:
                for (const StringTemplatePart& part : cast<ExprStringTemplate>(expr).parts) {
                    if (!part.isLiteral) collectCallsFromExpr(part.expr, calls);
                }
                break;
            case ExprKind::TupleLit: exprs(cast<ExprTupleLit>(expr).elements, calls); break;
            case ExprKind::VariantLit: exprs(cast<ExprVariantLit>(expr).elements, calls); break;
            case ExprKind::TupleAccess: collectCallsFromExpr(cast<ExprTupleAccess>(expr).target, calls); break;
            case ExprKind::CatchExpr: {
                const ExprCatchExpr& e = cast<ExprCatchExpr>(expr);
                collectCallsFromExpr(e.expr, calls);
                collectCallsFromExpr(e.fallback, calls);
                break;
            }
            case ExprKind::TryPropagate: collectCallsFromExpr(cast<ExprTryPropagate>(expr).expr, calls); break;
            case ExprKind::Seal: collectCallsFromExpr(cast<ExprSeal>(expr).value, calls); break;
            case ExprKind::IfExpr: {
                const ExprIfExpr& e = cast<ExprIfExpr>(expr);
                collectCallsFromExpr(e.condition, calls);
                collectCallsFromExpr(e.thenExpr, calls);
                collectCallsFromExpr(e.elseExpr, calls);
                break;
            }
            case ExprKind::Lambda: stmts(cast<ExprLambda>(expr).body, calls); break;
            case ExprKind::NamedArg: collectCallsFromExpr(cast<ExprNamedArg>(expr).value, calls); break;
            case ExprKind::NullLiteral: break;
            case ExprKind::NullCoalesce: {
                const ExprNullCoalesce& e = cast<ExprNullCoalesce>(expr);
                collectCallsFromExpr(e.left, calls);
                collectCallsFromExpr(e.right, calls);
                break;
            }
            case ExprKind::Cast: collectCallsFromExpr(cast<ExprCast>(expr).expr, calls); break;
            case ExprKind::IsCheck: collectCallsFromExpr(cast<ExprIsCheck>(expr).expr, calls); break;
            case ExprKind::InlineForArgs: {
                const ExprInlineForArgs& e = cast<ExprInlineForArgs>(expr);
                collectCallsFromExpr(e.iterable, calls);
                collectCallsFromExpr(e.body, calls);
                break;
            }
            case ExprKind::InCheck: {
                const ExprInCheck& e = cast<ExprInCheck>(expr);
                collectCallsFromExpr(e.value, calls);
                collectCallsFromExpr(e.collection, calls);
                break;
            }
            case ExprKind::MapLit:
                for (const auto& [k, v] : cast<ExprMapLit>(expr).entries) {
                    collectCallsFromExpr(k, calls);
                    collectCallsFromExpr(v, calls);
                }
                break;
            case ExprKind::Alloc: collectCallsFromExpr(cast<ExprAlloc>(expr).value, calls); break;
            case ExprKind::Deref: collectCallsFromExpr(cast<ExprDeref>(expr).target, calls); break;
            case ExprKind::Isolated: collectCallsFromExpr(cast<ExprIsolated>(expr).value, calls); break;
            case ExprKind::Await: collectCallsFromExpr(cast<ExprAwait>(expr).value, calls); break;
            case ExprKind::Inject: break;
            case ExprKind::Spread: collectCallsFromExpr(cast<ExprSpread>(expr).array, calls); break;
            case ExprKind::SafeMember: collectCallsFromExpr(cast<ExprSafeMember>(expr).target, calls); break;
            case ExprKind::IntLiteral:
            case ExprKind::DoubleLiteral:
            case ExprKind::StringLiteral:
            case ExprKind::BoolLiteral:
            case ExprKind::CharLiteral:
            case ExprKind::Identifier:
            case ExprKind::UpperScopeAccess:
                break;
            // Macros are expanded before effect checking; unreachable.
            case ExprKind::MetaInvoke: break;
            case ExprKind::Slice: break;
        }
    }
};

}  // namespace

EffectResult check(const Program& program) {
    std::vector<std::string> errors;
    std::vector<const FuncDecl*> functions;
    std::unordered_set<std::string> knownFunctions;
    for (const TopLevel& item : program.items) {
        if (const TopLevelFunc* f = as<TopLevelFunc>(item)) {
            functions.push_back(&f->decl);
            knownFunctions.insert(f->decl.name);
        }
    }
    OrderedMap<std::string, Effect> effectMap;
    Collector collector;

    // First pass: functions that call external (unknown) functions.
    for (const FuncDecl* func : functions) {
        Calls calls = collector.collectCalls(func->body);
        bool hasExternalCall = false;
        for (const std::string& call : calls) hasExternalCall = hasExternalCall || !knownFunctions.count(call);
        effectMap.set(func->name, hasExternalCall || collector.exchangesStorage ? Effect::IMPURE : Effect::PURE);
    }

    // Second pass: propagate impurity until stable.
    bool changed = true;
    while (changed) {
        changed = false;
        for (const FuncDecl* func : functions) {
            const Effect* current = effectMap.get(func->name);
            if (current && *current == Effect::IMPURE) continue;
            Calls calls = collector.collectCalls(func->body);
            bool callsImpure = false;
            for (const std::string& call : calls) {
                const Effect* effect = effectMap.get(call);
                callsImpure = callsImpure || (effect && *effect == Effect::IMPURE);
            }
            if (callsImpure) {
                effectMap.set(func->name, Effect::IMPURE);
                changed = true;
            }
        }
    }

    EffectResult result;
    for (const auto& [name, effect] : effectMap) result.effects.push_back({name, effect});
    result.errors = std::move(errors);
    return result;
}

}  // namespace EffectChecker
}  // namespace azora
