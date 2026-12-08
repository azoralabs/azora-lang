// Signature access checks (see signature_access_checker.h).
#include "semantic/signature_access_checker.h"

#include "base/ordered.h"
#include "base/text.h"
#include "ir/mangling.h"

#include <memory>
#include <unordered_set>

namespace azora {
namespace SignatureAccessChecker {

namespace {

using CallList = std::vector<std::pair<std::string, int32_t>>;

/** One function's outgoing calls, with the line each was written on. */
struct Calls {
    const FuncDecl* decl = nullptr;
    CallList out;
};

/** One route from a boundary to a signature-only function, nearest first. */
struct Route {
    std::string target;
    int32_t line = 0;
    std::vector<std::string> through;
};

/** A decorator's name without the scope it was declared in. */
std::string named(const std::string& name) { return substringAfterLast(name, "__"); }

void walkExpr(const Expr& e, CallList& out);

void walkStmts(const std::vector<Stmt>& body, CallList& out);

void walkStmt(const Stmt& s, CallList& out) {
    switch (s.kind()) {
        case StmtKind::ExprStmt: walkExpr(cast<StmtExprStmt>(s).expr, out); break;
        case StmtKind::Return:
            if (const Expr& v = cast<StmtReturn>(s).value) walkExpr(v, out);
            break;
        case StmtKind::VarDecl: walkExpr(cast<StmtVarDecl>(s).initializer, out); break;
        case StmtKind::FinDecl: walkExpr(cast<StmtFinDecl>(s).initializer, out); break;
        case StmtKind::LetDecl: walkExpr(cast<StmtLetDecl>(s).initializer, out); break;
        case StmtKind::RemDecl: walkExpr(cast<StmtRemDecl>(s).initializer, out); break;
        case StmtKind::Assignment: walkExpr(cast<StmtAssignment>(s).value, out); break;
        case StmtKind::MemberAssign:
            walkExpr(cast<StmtMemberAssign>(s).target, out);
            walkExpr(cast<StmtMemberAssign>(s).value, out);
            break;
        case StmtKind::Exchange:
            walkExpr(cast<StmtExchange>(s).left, out);
            walkExpr(cast<StmtExchange>(s).right, out);
            break;
        case StmtKind::IndexAssign: {
            const StmtIndexAssign& a = cast<StmtIndexAssign>(s);
            walkExpr(a.target, out);
            walkExpr(a.index, out);
            walkExpr(a.value, out);
            break;
        }
        case StmtKind::If: {
            const StmtIf& i = cast<StmtIf>(s);
            walkExpr(i.condition, out);
            walkStmts(i.thenBranch, out);
            if (i.elseBranch) walkStmts(*i.elseBranch, out);
            break;
        }
        case StmtKind::While:
            walkExpr(cast<StmtWhile>(s).condition, out);
            walkStmts(cast<StmtWhile>(s).body, out);
            break;
        case StmtKind::For: {
            const StmtFor& f = cast<StmtFor>(s);
            walkExpr(f.iterable, out);
            if (f.step) walkExpr(f.step, out);
            walkStmts(f.body, out);
            break;
        }
        case StmtKind::Loop: walkStmts(cast<StmtLoop>(s).body, out); break;
        case StmtKind::Scope: walkStmts(cast<StmtScope>(s).body, out); break;
        case StmtKind::UsingContext:
            for (const Expr& v : cast<StmtUsingContext>(s).values) walkExpr(v, out);
            walkStmts(cast<StmtUsingContext>(s).body, out);
            break;
        case StmtKind::Effect: walkStmts(cast<StmtEffect>(s).body, out); break;
        case StmtKind::Defer: walkStmts(cast<StmtDefer>(s).body, out); break;
        case StmtKind::Try:
            walkStmts(cast<StmtTry>(s).body, out);
            if (cast<StmtTry>(s).catchBody) walkStmts(*cast<StmtTry>(s).catchBody, out);
            break;
        case StmtKind::When: {
            const StmtWhen& w = cast<StmtWhen>(s);
            walkExpr(w.scrutinee, out);
            for (const WhenBranch& b : w.branches) walkStmts(b.body, out);
            if (w.elseBranch) walkStmts(*w.elseBranch, out);
            break;
        }
        case StmtKind::Throw: walkExpr(cast<StmtThrow>(s).value, out); break;
        case StmtKind::Yield: walkExpr(cast<StmtYield>(s).value, out); break;
        default: break;
    }
}

void walkStmts(const std::vector<Stmt>& body, CallList& out) {
    for (const Stmt& s : body) walkStmt(s, out);
}

void walkExpr(const Expr& e, CallList& out) {
    switch (e.kind()) {
        case ExprKind::Call: {
            const ExprCall& c = cast<ExprCall>(e);
            out.emplace_back(c.callee, c.line);
            for (const Expr& a : c.args) walkExpr(a, out);
            if (c.receiver) walkExpr(c.receiver, out);
            break;
        }
        case ExprKind::MethodCall: {
            const ExprMethodCall& m = cast<ExprMethodCall>(e);
            out.emplace_back(m.name, m.line);
            walkExpr(m.target, out);
            for (const Expr& a : m.args) walkExpr(a, out);
            break;
        }
        case ExprKind::Member: walkExpr(cast<ExprMember>(e).target, out); break;
        case ExprKind::Index:
            walkExpr(cast<ExprIndex>(e).target, out);
            walkExpr(cast<ExprIndex>(e).index, out);
            break;
        case ExprKind::Binary:
            walkExpr(cast<ExprBinary>(e).left, out);
            walkExpr(cast<ExprBinary>(e).right, out);
            break;
        case ExprKind::Unary: walkExpr(cast<ExprUnary>(e).operand, out); break;
        case ExprKind::Grouping: walkExpr(cast<ExprGrouping>(e).expr, out); break;
        case ExprKind::Cast: walkExpr(cast<ExprCast>(e).expr, out); break;
        case ExprKind::IfExpr: {
            const ExprIfExpr& i = cast<ExprIfExpr>(e);
            walkExpr(i.condition, out);
            walkExpr(i.thenExpr, out);
            walkExpr(i.elseExpr, out);
            break;
        }
        case ExprKind::Isolated: walkExpr(cast<ExprIsolated>(e).value, out); break;
        case ExprKind::Seal: walkExpr(cast<ExprSeal>(e).value, out); break;
        case ExprKind::Await: walkExpr(cast<ExprAwait>(e).value, out); break;
        case ExprKind::Spread: walkExpr(cast<ExprSpread>(e).array, out); break;
        case ExprKind::NamedArg: walkExpr(cast<ExprNamedArg>(e).value, out); break;
        case ExprKind::InlineForArgs:
            walkExpr(cast<ExprInlineForArgs>(e).iterable, out);
            walkExpr(cast<ExprInlineForArgs>(e).body, out);
            break;
        // A block written inside the body is part of it.
        case ExprKind::Lambda: walkStmts(cast<ExprLambda>(e).body, out); break;
        case ExprKind::StringTemplate:
            for (const StringTemplatePart& part : cast<ExprStringTemplate>(e).parts) {
                if (!part.isLiteral) walkExpr(part.expr, out);
            }
            break;
        case ExprKind::ArrayLiteral:
            for (const Expr& x : cast<ExprArrayLiteral>(e).elements) walkExpr(x, out);
            break;
        case ExprKind::SetLiteral:
            for (const Expr& x : cast<ExprSetLiteral>(e).elements) walkExpr(x, out);
            break;
        case ExprKind::MapLit:
            for (const auto& [k, v] : cast<ExprMapLit>(e).entries) {
                walkExpr(k, out);
                walkExpr(v, out);
            }
            break;
        case ExprKind::TupleLit:
            for (const Expr& x : cast<ExprTupleLit>(e).elements) walkExpr(x, out);
            break;
        default: break;
    }
}

bool annotated(const FuncDecl& decl, const std::string& name) {
    for (const Annotation& a : decl.annotations) {
        if (named(a.name) == name) return true;
    }
    return false;
}

/** The first route from [boundary] to a signature-only function: breadth-first, so the shortest. */
std::optional<Route> reach(const FuncDecl& boundary, const OrderedMap<std::string, std::shared_ptr<Calls>>& functions,
                           const std::unordered_set<std::string>& signatureOnly, const std::unordered_set<std::string>& provides) {
    std::unordered_set<std::string> seen{boundary.name};
    std::vector<std::pair<std::string, std::vector<std::string>>> frontier{{boundary.name, {}}};
    while (!frontier.empty()) {
        std::vector<std::pair<std::string, std::vector<std::string>>> next;
        for (const auto& [name, through] : frontier) {
            const std::shared_ptr<Calls>* calls = functions.get(name);
            if (!calls) continue;
            for (const auto& [callee, line] : (*calls)->out) {
                // Serving a declared parameter is the declaration being honoured.
                if (provides.count(callee) || provides.count(named(callee))) continue;
                if (signatureOnly.count(callee) || signatureOnly.count(named(callee))) return Route{callee, line, through};
                if (seen.insert(callee).second) {
                    std::vector<std::string> path = through;
                    path.push_back(callee);
                    next.emplace_back(callee, std::move(path));
                }
            }
        }
        frontier = std::move(next);
    }
    return std::nullopt;
}

std::string describe(const FuncDecl& boundary, const Route& route) {
    std::string what = sourceSymbol(route.target);
    std::string who = sourceSymbol(boundary.name);
    std::string ask = "ask for what it returns as a parameter of '" + who + "' instead";
    if (route.through.empty()) {
        return "line " + str(route.line) + ": '" + what + "' cannot be called inside '" + who +
               "', which declares what it touches in its signature - " + ask;
    }
    std::vector<std::string> path;
    for (const std::string& s : route.through) path.push_back(sourceSymbol(s));
    return "line " + str(route.line) + ": '" + who + "' reaches '" + what + "' through " + join(path, " -> ") +
           ", and declares what it touches in its signature - " + ask;
}

}  // namespace

std::vector<std::string> check(const Program& program) {
    std::unordered_set<std::string> boundaryNames;
    for (const TopLevel& item : program.items) {
        const TopLevelDeco* deco = as<TopLevelDeco>(item);
        if (!deco) continue;
        for (const Annotation& a : deco->annotations) {
            if (named(a.name) == "DeclaresAccess") {
                boundaryNames.insert(named(deco->name));
                break;
            }
        }
    }
    if (boundaryNames.empty()) return {};

    // Indexed by the declared name and by its tail.
    OrderedMap<std::string, std::shared_ptr<Calls>> functions;
    std::unordered_set<std::string> signatureOnly;
    std::unordered_set<std::string> provides;
    std::vector<const FuncDecl*> boundaries;
    auto consider = [&](const FuncDecl& decl) {
        auto outgoing = std::make_shared<Calls>();
        outgoing->decl = &decl;
        walkStmts(decl.body, outgoing->out);
        functions.set(decl.name, outgoing);
        functions.getOrPut(named(decl.name), outgoing);
        if (annotated(decl, "SignatureOnly")) {
            signatureOnly.insert(decl.name);
            signatureOnly.insert(named(decl.name));
        }
        if (annotated(decl, "ProvidesAccess")) {
            provides.insert(decl.name);
            provides.insert(named(decl.name));
        }
        for (const Annotation& a : decl.annotations) {
            if (boundaryNames.count(named(a.name))) {
                boundaries.push_back(&decl);
                break;
            }
        }
    };
    for (const TopLevel& item : program.items) {
        if (const TopLevelFunc* f = as<TopLevelFunc>(item)) consider(f->decl);
        else if (const TopLevelImpl* impl = as<TopLevelImpl>(item)) for (const FuncDecl& m : impl->methods) consider(m);
        else if (const TopLevelSolo* solo = as<TopLevelSolo>(item)) for (const FuncDecl& m : solo->methods) consider(m);
    }
    if (signatureOnly.empty() || boundaries.empty()) return {};

    std::vector<std::string> errors;
    for (const FuncDecl* boundary : boundaries) {
        if (std::optional<Route> route = reach(*boundary, functions, signatureOnly, provides)) errors.push_back(describe(*boundary, *route));
    }
    return errors;
}

}  // namespace SignatureAccessChecker
}  // namespace azora
