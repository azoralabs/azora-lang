// Inlining of blocks passed to `inline` callables.
//
// `rows.forEach { row -> … }` becomes the loop `forEach` is written as, with the
// block's statements where its call to the block was. Done on the tree so every
// backend gets it, and only where the result is a statement.
#include "semantic/inline_callables.h"

#include <unordered_map>
#include <unordered_set>

namespace azora {
namespace InlineCallables {

namespace {

bool inlineCallable(const Param& p) {
    const TypeRefFunction* f = as<TypeRefFunction>(p.type);
    return f && f->isInline;
}

/** Members that take an `inline` block, by name; a name of more than one is left out. */
std::unordered_map<std::string, const FuncDecl*> collect(const Program& program) {
    std::unordered_map<std::string, const FuncDecl*> found;
    std::unordered_set<std::string> ambiguous;
    auto consider = [&](const FuncDecl& decl) {
        if (decl.body.empty()) return;
        bool any = false;
        for (const Param& p : decl.params) any = any || inlineCallable(p);
        if (!any) return;
        auto [it, inserted] = found.insert_or_assign(decl.name, &decl);
        (void)it;
        if (!inserted) ambiguous.insert(decl.name);
    };
    for (const TopLevel& item : program.items) {
        if (const TopLevelFunc* f = as<TopLevelFunc>(item)) consider(f->decl);
        else if (const TopLevelImpl* impl = as<TopLevelImpl>(item)) {
            for (const FuncDecl& m : impl->methods) consider(m);
        }
    }
    for (const std::string& name : ambiguous) found.erase(name);
    return found;
}

/** One expansion: the callee's body with its bindings filled in and its call to the block replaced by the block. */
struct Body {
    Arena& arena;
    OrderedMap<std::string, Expr> bindings;
    std::string blockName;
    const ExprLambda* block;

    std::vector<Stmt> body(const std::vector<Stmt>& statements) {
        std::vector<Stmt> out;
        for (const Stmt& statement : statements) {
            const StmtExprStmt* es = as<StmtExprStmt>(statement);
            const ExprCall* called = es ? as<ExprCall>(es->expr) : nullptr;
            if (called && called->callee == blockName) {
                // `body(row)` - the block runs here, its arguments substituted into the caller's terms first.
                OrderedMap<std::string, Expr> inner = bindings;
                for (size_t i = 0; i < block->params.size(); i++) {
                    if (i < called->args.size()) inner.set(block->params[i].name, expr(called->args[i]));
                }
                std::vector<Stmt> blockBody;
                for (const Stmt& s : block->body) blockBody.push_back(asStatement(s));
                Body nested{arena, inner, "", block};
                std::vector<Stmt> expanded = nested.body(blockBody);
                out.insert(out.end(), expanded.begin(), expanded.end());
            } else {
                out.push_back(stmt(statement));
            }
        }
        return out;
    }

    /** A block written as a single expression carries it as a `return`; here it is a statement. */
    Stmt asStatement(const Stmt& s) {
        const StmtReturn* r = as<StmtReturn>(s);
        if (r && r->value) return make(arena, StmtExprStmt{r->value, r->line, r->column});
        return s;
    }

    std::optional<std::vector<Stmt>> optBody(const std::optional<std::vector<Stmt>>& b) {
        if (!b) return std::nullopt;
        return body(*b);
    }

    Stmt stmt(const Stmt& s) {
        switch (s.kind()) {
            case StmtKind::ExprStmt: {
                StmtExprStmt c = cast<StmtExprStmt>(s);
                c.expr = expr(c.expr);
                return make(arena, std::move(c));
            }
            case StmtKind::Return: {
                StmtReturn c = cast<StmtReturn>(s);
                if (c.value) c.value = expr(c.value);
                return make(arena, std::move(c));
            }
            case StmtKind::VarDecl: {
                StmtVarDecl c = cast<StmtVarDecl>(s);
                c.initializer = expr(c.initializer);
                return make(arena, std::move(c));
            }
            case StmtKind::FinDecl: {
                StmtFinDecl c = cast<StmtFinDecl>(s);
                c.initializer = expr(c.initializer);
                return make(arena, std::move(c));
            }
            case StmtKind::LetDecl: {
                StmtLetDecl c = cast<StmtLetDecl>(s);
                c.initializer = expr(c.initializer);
                return make(arena, std::move(c));
            }
            case StmtKind::Assignment: {
                StmtAssignment c = cast<StmtAssignment>(s);
                c.value = expr(c.value);
                return make(arena, std::move(c));
            }
            case StmtKind::MemberAssign: {
                StmtMemberAssign c = cast<StmtMemberAssign>(s);
                c.target = expr(c.target);
                c.value = expr(c.value);
                return make(arena, std::move(c));
            }
            case StmtKind::Exchange: {
                StmtExchange c = cast<StmtExchange>(s);
                c.left = expr(c.left);
                c.right = expr(c.right);
                return make(arena, std::move(c));
            }
            case StmtKind::IndexAssign: {
                StmtIndexAssign c = cast<StmtIndexAssign>(s);
                c.target = expr(c.target);
                c.index = expr(c.index);
                c.value = expr(c.value);
                return make(arena, std::move(c));
            }
            case StmtKind::If: {
                StmtIf c = cast<StmtIf>(s);
                c.condition = expr(c.condition);
                c.thenBranch = body(c.thenBranch);
                c.elseBranch = optBody(c.elseBranch);
                return make(arena, std::move(c));
            }
            case StmtKind::While: {
                StmtWhile c = cast<StmtWhile>(s);
                c.condition = expr(c.condition);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::For: {
                StmtFor c = cast<StmtFor>(s);
                c.iterable = expr(c.iterable);
                if (c.step) c.step = expr(c.step);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::Loop: {
                StmtLoop c = cast<StmtLoop>(s);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::Scope: {
                StmtScope c = cast<StmtScope>(s);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::When: {
                StmtWhen c = cast<StmtWhen>(s);
                c.scrutinee = expr(c.scrutinee);
                for (WhenBranch& b : c.branches) b.body = body(b.body);
                c.elseBranch = optBody(c.elseBranch);
                return make(arena, std::move(c));
            }
            default:
                return s;
        }
    }

    Expr expr(const Expr& e) {
        switch (e.kind()) {
            case ExprKind::Identifier: {
                const Expr* bound = bindings.get(cast<ExprIdentifier>(e).name);
                return bound ? *bound : e;
            }
            case ExprKind::Call: {
                ExprCall c = cast<ExprCall>(e);
                for (Expr& a : c.args) a = expr(a);
                if (c.receiver) c.receiver = expr(c.receiver);
                return make(arena, std::move(c));
            }
            case ExprKind::MethodCall: {
                ExprMethodCall c = cast<ExprMethodCall>(e);
                c.target = expr(c.target);
                for (Expr& a : c.args) a = expr(a);
                return make(arena, std::move(c));
            }
            case ExprKind::Member: {
                ExprMember c = cast<ExprMember>(e);
                c.target = expr(c.target);
                return make(arena, std::move(c));
            }
            case ExprKind::Index: {
                ExprIndex c = cast<ExprIndex>(e);
                c.target = expr(c.target);
                c.index = expr(c.index);
                return make(arena, std::move(c));
            }
            case ExprKind::Binary: {
                ExprBinary c = cast<ExprBinary>(e);
                c.left = expr(c.left);
                c.right = expr(c.right);
                return make(arena, std::move(c));
            }
            case ExprKind::Unary: {
                ExprUnary c = cast<ExprUnary>(e);
                c.operand = expr(c.operand);
                return make(arena, std::move(c));
            }
            case ExprKind::IncDec: {
                ExprIncDec c = cast<ExprIncDec>(e);
                c.target = expr(c.target);
                return make(arena, std::move(c));
            }
            case ExprKind::Grouping: {
                ExprGrouping c = cast<ExprGrouping>(e);
                c.expr = expr(c.expr);
                return make(arena, std::move(c));
            }
            case ExprKind::Cast: {
                ExprCast c = cast<ExprCast>(e);
                c.expr = expr(c.expr);
                return make(arena, std::move(c));
            }
            case ExprKind::StringTemplate: {
                ExprStringTemplate c = cast<ExprStringTemplate>(e);
                for (StringTemplatePart& part : c.parts) {
                    if (!part.isLiteral) part = exprPart(expr(part.expr));
                }
                return make(arena, std::move(c));
            }
            default:
                return e;
        }
    }
};

struct Rewriter {
    Arena& arena;
    const std::unordered_map<std::string, const FuncDecl*>& inlinable;

    std::vector<Stmt> body(const std::vector<Stmt>& statements) {
        std::vector<Stmt> out;
        for (const Stmt& statement : statements) {
            if (std::optional<std::vector<Stmt>> spliced = splice(statement)) {
                out.insert(out.end(), spliced->begin(), spliced->end());
            } else {
                out.push_back(recurse(statement));
            }
        }
        return out;
    }

    /** The statements a call expands to, or none when it is not one that expands. */
    std::optional<std::vector<Stmt>> splice(const Stmt& statement) {
        const StmtExprStmt* es = as<StmtExprStmt>(statement);
        const ExprMethodCall* callExpr = es ? as<ExprMethodCall>(es->expr) : nullptr;
        if (!callExpr) return std::nullopt;
        auto found = inlinable.find(callExpr->name);
        if (found == inlinable.end()) return std::nullopt;
        const FuncDecl& callee = *found->second;
        int64_t blockIndex = -1;
        for (size_t i = 0; i < callee.params.size(); i++) {
            if (inlineCallable(callee.params[i])) {
                blockIndex = (int64_t)i;
                break;
            }
        }
        const ExprLambda* block = blockIndex >= 0 && (size_t)blockIndex < callExpr->args.size() ? as<ExprLambda>(callExpr->args[(size_t)blockIndex]) : nullptr;
        if (!block) return std::nullopt;
        // The callee's own bindings: its receiver is what the call was made on, its parameters the arguments.
        OrderedMap<std::string, Expr> bindings;
        bindings.set(callee.receiverName, callExpr->target);
        for (size_t index = 0; index < callee.params.size(); index++) {
            if ((int64_t)index != blockIndex && index < callExpr->args.size()) bindings.set(callee.params[index].name, callExpr->args[index]);
        }
        Body expansion{arena, bindings, callee.params[(size_t)blockIndex].name, block};
        return expansion.body(callee.body);
    }

    Stmt recurse(const Stmt& statement) {
        switch (statement.kind()) {
            case StmtKind::If: {
                StmtIf c = cast<StmtIf>(statement);
                c.thenBranch = body(c.thenBranch);
                if (c.elseBranch) c.elseBranch = body(*c.elseBranch);
                return make(arena, std::move(c));
            }
            case StmtKind::While: {
                StmtWhile c = cast<StmtWhile>(statement);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::For: {
                StmtFor c = cast<StmtFor>(statement);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::Loop: {
                StmtLoop c = cast<StmtLoop>(statement);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::Scope: {
                StmtScope c = cast<StmtScope>(statement);
                c.body = body(c.body);
                return make(arena, std::move(c));
            }
            case StmtKind::When: {
                StmtWhen c = cast<StmtWhen>(statement);
                for (WhenBranch& b : c.branches) b.body = body(b.body);
                if (c.elseBranch) c.elseBranch = body(*c.elseBranch);
                return make(arena, std::move(c));
            }
            default:
                return statement;
        }
    }
};

}  // namespace

Program apply(Arena& arena, const Program& program) {
    std::unordered_map<std::string, const FuncDecl*> inlinable = collect(program);
    if (inlinable.empty()) return program;
    Rewriter rewriter{arena, inlinable};
    Program out = program;
    for (TopLevel& item : out.items) {
        if (const TopLevelFunc* f = as<TopLevelFunc>(item)) {
            // A precompiled body is not lowered here, so nothing is spliced into it.
            if (f->decl.precompiled) continue;
            TopLevelFunc c = *f;
            c.decl.body = rewriter.body(c.decl.body);
            item = make(arena, std::move(c));
        } else if (const TopLevelImpl* impl = as<TopLevelImpl>(item)) {
            TopLevelImpl c = *impl;
            for (FuncDecl& m : c.methods) {
                if (!m.precompiled) m.body = rewriter.body(m.body);
            }
            item = make(arena, std::move(c));
        }
    }
    return out;
}

}  // namespace InlineCallables
}  // namespace azora
