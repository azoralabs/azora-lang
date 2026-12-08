// The allocation/drop analysis.
//
// Runs after types are fully resolved (post-CTCE stabilization), because
// CTCE-generated code may introduce new allocations. In the current language
// (no alloc/drop) it reports locals nothing reads and assignments to names
// nothing defined, and checks borrow bindings.
#include "semantic/alloc_drop_analyzer.h"

#include "base/ordered.h"
#include "frontend/ast_util.h"
#include "frontend/suppressions.h"
#include "ir/mangling.h"

#include <unordered_set>

namespace azora {
namespace AllocDropAnalyzer {

namespace {

using Names = std::unordered_set<std::string>;

void analyzeStmt(const Stmt& stmt, Names& defined, Names& used, std::vector<std::string>& errors);
void collectUsedVars(const Expr& expr, Names& used);

void analyzeStmts(const std::vector<Stmt>& body, Names& defined, Names& used, std::vector<std::string>& errors) {
    for (const Stmt& s : body) analyzeStmt(s, defined, used, errors);
}

/**
 * Whether [func] may report locals nothing reads. `@Supress(kind: .Unused)` on the
 * function answers for its body; on the `module` header it does not.
 */
bool reportsUnused(const FuncDecl& func) { return !Suppressions::suppressesUnused(func.annotations); }

/** `let m: User! = user.!` - the borrow sigil wraps the place it borrows. */
bool isPlace(const Expr& expression) {
    switch (expression.kind()) {
        case ExprKind::Identifier:
        case ExprKind::Member:
        case ExprKind::Index:
        case ExprKind::Deref:
            return true;
        case ExprKind::Grouping:
            return isPlace(cast<ExprGrouping>(expression).expr);
        case ExprKind::Isolated: {
            const ExprIsolated& i = cast<ExprIsolated>(expression);
            return isBorrow(i.op) && isPlace(i.value);
        }
        case ExprKind::Cast: {
            // A reference cast changes the view of an existing place. It does
            // not turn a temporary constructor/call result into stable storage.
            const ExprCast& c = cast<ExprCast>(expression);
            return c.kind == CastKind::STATIC && is<TypeRefReference>(c.targetType) && isPlace(c.expr);
        }
        default:
            return false;
    }
}

/** `view()`, `holder.peek()`: what it gives depends on what it declares it returns. */
bool isCall(const Expr& expression) {
    if (const ExprGrouping* grouping = as<ExprGrouping>(expression)) return isCall(grouping->expr);
    return is<ExprCall>(expression) || is<ExprMethodCall>(expression);
}

void validateReferenceBinding(const TypeAnnotation& annotation, const Expr& initializer,
                              /** `var`, `val`, `fin` or `let`. */
                              const std::string& keyword, int32_t line, std::vector<std::string>& errors) {
    const TypeRefReference* reference = as<TypeRefReference>(annotation.ref);
    if (!reference) return;
    std::string ln = std::to_string(line);
    // A call may lend a borrow (`func view(): Box&`) or return a value of its
    // own; the type resolver, which knows which, judges it.
    if (!isPlace(initializer) && !isCall(initializer)) {
        errors.push_back("line " + ln + ": " + spelling(reference->kind) + " must borrow a stable variable, field, index, or dereference");
    }
    // A borrow binding is never rebound, so not `var` or `val`. A mutable borrow
    // is held by `let`; `fin` fixes the value as well, which is a shared borrow's job.
    std::string shown = toString(annotation.ref);
    if (reference->kind == RefKind::MUTABLE) {
        if (keyword == "let") {
        } else if (keyword == "fin") {
            errors.push_back("line " + ln + ": a mutable borrow binding ('" + shown + "') must use 'let': 'fin' would forbid changing what it borrows");
        } else {
            errors.push_back("line " + ln + ": a mutable borrow binding ('" + shown + "') must use 'let': a borrow is not rebound");
        }
    } else if (keyword != "fin" && keyword != "let") {
        errors.push_back("line " + ln + ": a borrow binding ('" + shown + "') must use 'fin' or 'let': a borrow is not rebound");
    }
}

void analyzeFunction(const FuncDecl& func, std::vector<std::string>& errors, const Names& globalNames) {
    Names defined;
    Names used;
    // Parameters and global variables are always defined.
    defined.insert(globalNames.begin(), globalNames.end());
    for (const Param& param : func.params) defined.insert(param.name);
    for (const Stmt& stmt : func.body) analyzeStmt(stmt, defined, used, errors);

    // Warn about unused variables (not params - those may be part of the API contract).
    OrderedMap<std::string, int32_t> declaredLocals;
    for (const Stmt& stmt : func.body) {
        if (const StmtVarDecl* v = as<StmtVarDecl>(stmt)) declaredLocals.set(v->name, v->line);
        if (const StmtFinDecl* f = as<StmtFinDecl>(stmt)) declaredLocals.set(f->name, f->line);
    }
    for (const auto& [local, line] : declaredLocals) {
        if (!used.count(local) && reportsUnused(func)) {
            errors.push_back("warning: line " + std::to_string(line) + ": variable '" + local + "' in function '" + func.name + "' is never used");
        }
    }
}

void analyzeStmt(const Stmt& stmt, Names& defined, Names& used, std::vector<std::string>& errors) {
    switch (stmt.kind()) {
        case StmtKind::None:
        case StmtKind::Import:
            break;
        case StmtKind::VarDecl: {
            const StmtVarDecl& s = cast<StmtVarDecl>(stmt);
            validateReferenceBinding(s.type, s.initializer, s.valueMutable ? "var" : "val", s.line, errors);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::FinDecl: {
            const StmtFinDecl& s = cast<StmtFinDecl>(stmt);
            validateReferenceBinding(s.type, s.initializer, "fin", s.line, errors);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::Assignment: {
            const StmtAssignment& s = cast<StmtAssignment>(stmt);
            if (!defined.count(s.name)) {
                errors.push_back("line " + std::to_string(s.line) + ": assignment to undefined variable '" + sourceSymbol(s.name) + "'");
            }
            collectUsedVars(s.value, used);
            break;
        }
        case StmtKind::Return: {
            const StmtReturn& s = cast<StmtReturn>(stmt);
            if (s.value) collectUsedVars(s.value, used);
            break;
        }
        case StmtKind::ExprStmt:
            collectUsedVars(cast<StmtExprStmt>(stmt).expr, used);
            break;
        case StmtKind::If: {
            const StmtIf& s = cast<StmtIf>(stmt);
            collectUsedVars(s.condition, used);
            analyzeStmts(s.thenBranch, defined, used, errors);
            if (s.elseBranch) analyzeStmts(*s.elseBranch, defined, used, errors);
            break;
        }
        case StmtKind::InlineIf: {
            const StmtInlineIf& s = cast<StmtInlineIf>(stmt);
            collectUsedVars(s.condition, used);
            analyzeStmts(s.thenBranch, defined, used, errors);
            if (s.elseBranch) analyzeStmts(*s.elseBranch, defined, used, errors);
            break;
        }
        case StmtKind::DeepInlineIf: {
            const StmtDeepInlineIf& s = cast<StmtDeepInlineIf>(stmt);
            collectUsedVars(s.condition, used);
            analyzeStmts(s.thenBranch, defined, used, errors);
            if (s.elseBranch) analyzeStmts(*s.elseBranch, defined, used, errors);
            break;
        }
        case StmtKind::DeepInlineBlock:
            analyzeStmts(cast<StmtDeepInlineBlock>(stmt).body, defined, used, errors);
            break;
        case StmtKind::NoInline:
            analyzeStmt(cast<StmtNoInline>(stmt).stmt, defined, used, errors);
            break;
        case StmtKind::InlineBlock:
            analyzeStmts(cast<StmtInlineBlock>(stmt).body, defined, used, errors);
            break;
        case StmtKind::InlineFor: {
            const StmtInlineFor& s = cast<StmtInlineFor>(stmt);
            collectUsedVars(s.iterable, used);
            analyzeStmts(s.body, defined, used, errors);
            break;
        }
        case StmtKind::InlineFin: {
            const StmtInlineFin& s = cast<StmtInlineFin>(stmt);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::InlineLet: {
            const StmtInlineLet& s = cast<StmtInlineLet>(stmt);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::InlineVar: {
            const StmtInlineVar& s = cast<StmtInlineVar>(stmt);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::InlineAssignment:
            collectUsedVars(cast<StmtInlineAssignment>(stmt).value, used);
            break;
        case StmtKind::LetDecl: {
            const StmtLetDecl& s = cast<StmtLetDecl>(stmt);
            validateReferenceBinding(s.type, s.initializer, "let", s.line, errors);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::Scope:
            analyzeStmts(cast<StmtScope>(stmt).body, defined, used, errors);
            break;
        case StmtKind::Assert: {
            const StmtAssert& s = cast<StmtAssert>(stmt);
            collectUsedVars(s.condition, used);
            collectUsedVars(s.message, used);
            break;
        }
        case StmtKind::Trace: {
            const StmtTrace& s = cast<StmtTrace>(stmt);
            if (s.level) collectUsedVars(s.level, used);
            collectUsedVars(s.message, used);
            break;
        }
        case StmtKind::InlineAssert: {
            const StmtInlineAssert& s = cast<StmtInlineAssert>(stmt);
            collectUsedVars(s.condition, used);
            collectUsedVars(s.message, used);
            break;
        }
        case StmtKind::InlineTrace: {
            const StmtInlineTrace& s = cast<StmtInlineTrace>(stmt);
            if (s.level) collectUsedVars(s.level, used);
            collectUsedVars(s.message, used);
            break;
        }
        case StmtKind::While: {
            const StmtWhile& s = cast<StmtWhile>(stmt);
            collectUsedVars(s.condition, used);
            analyzeStmts(s.body, defined, used, errors);
            break;
        }
        case StmtKind::For: {
            const StmtFor& s = cast<StmtFor>(stmt);
            if (const ExprRange* range = as<ExprRange>(s.iterable)) {
                collectUsedVars(range->from, used);
                collectUsedVars(range->to, used);
            } else {
                collectUsedVars(s.iterable, used);
            }
            if (s.step) collectUsedVars(s.step, used);
            defined.insert(s.name);
            analyzeStmts(s.body, defined, used, errors);
            break;
        }
        case StmtKind::Loop:
            analyzeStmts(cast<StmtLoop>(stmt).body, defined, used, errors);
            break;
        case StmtKind::Break:
        case StmtKind::Continue:
            break;
        case StmtKind::Exchange: {
            const StmtExchange& s = cast<StmtExchange>(stmt);
            collectUsedVars(s.left, used);
            collectUsedVars(s.right, used);
            break;
        }
        case StmtKind::IndexAssign: {
            const StmtIndexAssign& s = cast<StmtIndexAssign>(stmt);
            collectUsedVars(s.target, used);
            collectUsedVars(s.index, used);
            collectUsedVars(s.value, used);
            break;
        }
        case StmtKind::MemberAssign: {
            const StmtMemberAssign& s = cast<StmtMemberAssign>(stmt);
            collectUsedVars(s.target, used);
            collectUsedVars(s.value, used);
            break;
        }
        case StmtKind::DerefAssign: {
            const StmtDerefAssign& s = cast<StmtDerefAssign>(stmt);
            collectUsedVars(s.target, used);
            collectUsedVars(s.value, used);
            break;
        }
        case StmtKind::RemDecl: {
            const StmtRemDecl& s = cast<StmtRemDecl>(stmt);
            collectUsedVars(s.initializer, used);
            defined.insert(s.name);
            break;
        }
        case StmtKind::Effect: {
            const StmtEffect& s = cast<StmtEffect>(stmt);
            if (s.dependencies) {
                for (const Expr& d : *s.dependencies) collectUsedVars(d, used);
            }
            analyzeStmts(s.body, defined, used, errors);
            break;
        }
        case StmtKind::UsingContext: {
            const StmtUsingContext& s = cast<StmtUsingContext>(stmt);
            for (const Expr& v : s.values) collectUsedVars(v, used);
            analyzeStmts(s.body, defined, used, errors);
            break;
        }
        case StmtKind::When: {
            const StmtWhen& s = cast<StmtWhen>(stmt);
            collectUsedVars(s.scrutinee, used);
            for (const WhenBranch& branch : s.branches) {
                for (const Expr& p : branch.patterns) collectUsedVars(p, used);
                analyzeStmts(branch.body, defined, used, errors);
            }
            if (s.elseBranch) analyzeStmts(*s.elseBranch, defined, used, errors);
            break;
        }
        case StmtKind::Throw:
            collectUsedVars(cast<StmtThrow>(stmt).value, used);
            break;
        case StmtKind::Panic:
            collectUsedVars(cast<StmtPanic>(stmt).message, used);
            break;
        case StmtKind::Yield:
            collectUsedVars(cast<StmtYield>(stmt).value, used);
            break;
        case StmtKind::Try: {
            const StmtTry& s = cast<StmtTry>(stmt);
            analyzeStmts(s.body, defined, used, errors);
            if (s.catchName) defined.insert(*s.catchName);
            if (s.catchBody) analyzeStmts(*s.catchBody, defined, used, errors);
            break;
        }
        case StmtKind::Defer:
            analyzeStmts(cast<StmtDefer>(stmt).body, defined, used, errors);
            break;
    }
}

void collectAll(const std::vector<Expr>& exprs, Names& used) {
    for (const Expr& e : exprs) collectUsedVars(e, used);
}

void collectUsedVars(const Expr& expr, Names& used) {
    switch (expr.kind()) {
        case ExprKind::None:
            break;
        case ExprKind::InferredMember: {
            // `.(a, b)` / `.Name(a)` / `::name(a)` read their arguments; `::x` with
            // no static `x` on the expected type reads the enclosing scope's.
            const ExprInferredMember& e = cast<ExprInferredMember>(expr);
            if (e.ctorArgs) collectAll(*e.ctorArgs, used);
            if (e.scopeRead) used.insert(e.scopeRead->name);
            break;
        }
        case ExprKind::MapEntryArg: {
            const ExprMapEntryArg& e = cast<ExprMapEntryArg>(expr);
            collectUsedVars(e.key, used);
            collectUsedVars(e.value, used);
            break;
        }
        case ExprKind::Identifier: used.insert(cast<ExprIdentifier>(expr).name); break;
        case ExprKind::UpperScopeAccess: used.insert(cast<ExprUpperScopeAccess>(expr).name); break;
        case ExprKind::Binary: {
            const ExprBinary& e = cast<ExprBinary>(expr);
            collectUsedVars(e.left, used);
            collectUsedVars(e.right, used);
            break;
        }
        case ExprKind::Unary: collectUsedVars(cast<ExprUnary>(expr).operand, used); break;
        case ExprKind::IncDec: collectUsedVars(cast<ExprIncDec>(expr).target, used); break;
        case ExprKind::Call: collectAll(cast<ExprCall>(expr).args, used); break;
        case ExprKind::Grouping: collectUsedVars(cast<ExprGrouping>(expr).expr, used); break;
        case ExprKind::Range: {
            const ExprRange& e = cast<ExprRange>(expr);
            collectUsedVars(e.from, used);
            collectUsedVars(e.to, used);
            break;
        }
        case ExprKind::ArrayLiteral: collectAll(cast<ExprArrayLiteral>(expr).elements, used); break;
        case ExprKind::SetLiteral: collectAll(cast<ExprSetLiteral>(expr).elements, used); break;
        case ExprKind::Index: {
            const ExprIndex& e = cast<ExprIndex>(expr);
            collectUsedVars(e.target, used);
            collectUsedVars(e.index, used);
            break;
        }
        case ExprKind::Member: collectUsedVars(cast<ExprMember>(expr).target, used); break;
        case ExprKind::MethodCall: {
            const ExprMethodCall& e = cast<ExprMethodCall>(expr);
            collectUsedVars(e.target, used);
            collectAll(e.args, used);
            break;
        }
        case ExprKind::StringTemplate:
            for (const StringTemplatePart& part : cast<ExprStringTemplate>(expr).parts) {
                if (!part.isLiteral) collectUsedVars(part.expr, used);
            }
            break;
        case ExprKind::TupleLit: collectAll(cast<ExprTupleLit>(expr).elements, used); break;
        case ExprKind::VariantLit: collectAll(cast<ExprVariantLit>(expr).elements, used); break;
        case ExprKind::TupleAccess: collectUsedVars(cast<ExprTupleAccess>(expr).target, used); break;
        case ExprKind::CatchExpr: {
            const ExprCatchExpr& e = cast<ExprCatchExpr>(expr);
            collectUsedVars(e.expr, used);
            collectUsedVars(e.fallback, used);
            break;
        }
        case ExprKind::TryPropagate: collectUsedVars(cast<ExprTryPropagate>(expr).expr, used); break;
        case ExprKind::Seal: collectUsedVars(cast<ExprSeal>(expr).value, used); break;
        case ExprKind::IfExpr: {
            const ExprIfExpr& e = cast<ExprIfExpr>(expr);
            collectUsedVars(e.condition, used);
            collectUsedVars(e.thenExpr, used);
            collectUsedVars(e.elseExpr, used);
            break;
        }
        case ExprKind::Lambda: {
            // What a lambda reads, it reads from the scope around it. The lambda's
            // own declarations are its business, so what checking them would
            // report is not this function's to say.
            std::vector<std::string> ownErrors;
            Names ownDefined;
            for (const Stmt& statement : cast<ExprLambda>(expr).body) analyzeStmt(statement, ownDefined, used, ownErrors);
            break;
        }
        case ExprKind::NamedArg: collectUsedVars(cast<ExprNamedArg>(expr).value, used); break;
        case ExprKind::NullLiteral: break;
        case ExprKind::NullCoalesce: {
            const ExprNullCoalesce& e = cast<ExprNullCoalesce>(expr);
            collectUsedVars(e.left, used);
            collectUsedVars(e.right, used);
            break;
        }
        case ExprKind::Cast: collectUsedVars(cast<ExprCast>(expr).expr, used); break;
        case ExprKind::IsCheck: collectUsedVars(cast<ExprIsCheck>(expr).expr, used); break;
        case ExprKind::InlineForArgs: {
            const ExprInlineForArgs& e = cast<ExprInlineForArgs>(expr);
            collectUsedVars(e.iterable, used);
            collectUsedVars(e.body, used);
            break;
        }
        case ExprKind::InCheck: {
            const ExprInCheck& e = cast<ExprInCheck>(expr);
            collectUsedVars(e.value, used);
            collectUsedVars(e.collection, used);
            break;
        }
        case ExprKind::MapLit:
            for (const auto& [k, v] : cast<ExprMapLit>(expr).entries) {
                collectUsedVars(k, used);
                collectUsedVars(v, used);
            }
            break;
        case ExprKind::Alloc: collectUsedVars(cast<ExprAlloc>(expr).value, used); break;
        case ExprKind::Deref: collectUsedVars(cast<ExprDeref>(expr).target, used); break;
        case ExprKind::Isolated: collectUsedVars(cast<ExprIsolated>(expr).value, used); break;
        case ExprKind::Await: collectUsedVars(cast<ExprAwait>(expr).value, used); break;
        case ExprKind::Inject: break;
        case ExprKind::Spread: collectUsedVars(cast<ExprSpread>(expr).array, used); break;
        case ExprKind::SafeMember: collectUsedVars(cast<ExprSafeMember>(expr).target, used); break;
        case ExprKind::IntLiteral:
        case ExprKind::DoubleLiteral:
        case ExprKind::StringLiteral:
        case ExprKind::BoolLiteral:
        case ExprKind::CharLiteral:
            break;
        // Macros are expanded before alloc/drop analysis; unreachable.
        case ExprKind::MetaInvoke: break;
        case ExprKind::Slice: {
            const ExprSlice& e = cast<ExprSlice>(expr);
            collectUsedVars(e.target, used);
            if (e.start) collectUsedVars(e.start, used);
            if (e.stop) collectUsedVars(e.stop, used);
            if (e.step) collectUsedVars(e.step, used);
            break;
        }
    }
}

}  // namespace

std::vector<std::string> analyze(const Program& program) {
    std::vector<std::string> errors;
    // Global variable names (fin/var/let at top level), so assignments to them pass.
    Names globalNames;
    for (const TopLevel& item : program.items) {
        if (const TopLevelFinDecl* d = as<TopLevelFinDecl>(item)) globalNames.insert(d->name);
        else if (const TopLevelVarDecl* d = as<TopLevelVarDecl>(item)) globalNames.insert(d->name);
        else if (const TopLevelLetDecl* d = as<TopLevelLetDecl>(item)) globalNames.insert(d->name);
    }
    for (const TopLevel& item : program.items) {
        if (const TopLevelFunc* f = as<TopLevelFunc>(item)) analyzeFunction(f->decl, errors, globalNames);
    }
    return errors;
}

}  // namespace AllocDropAnalyzer
}  // namespace azora
