// Optional narrowing (see optional_narrowing.h).
#include "semantic/optional_narrowing.h"

namespace azora {
namespace OptionalNarrowing {

namespace {

std::optional<std::string> testedName(const Expr& expr) {
    if (const ExprGrouping* g = as<ExprGrouping>(expr)) return testedName(g->expr);
    if (const ExprIdentifier* id = as<ExprIdentifier>(expr)) return id->name;
    return std::nullopt;
}

/** The binding `x == null` or `null != x` tests, or none. */
std::optional<std::string> nullTested(const ExprBinary& test) {
    if (is<ExprNullLiteral>(test.right)) return testedName(test.left);
    if (is<ExprNullLiteral>(test.left)) return testedName(test.right);
    return std::nullopt;
}

std::vector<std::string> both(std::vector<std::string> a, const std::vector<std::string>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

}  // namespace

std::vector<std::string> proven(const Expr& condition, bool outcome) {
    switch (condition.kind()) {
        case ExprKind::Grouping: return proven(cast<ExprGrouping>(condition).expr, outcome);
        case ExprKind::Unary: {
            const ExprUnary& u = cast<ExprUnary>(condition);
            return u.op == TokenType::BANG ? proven(u.operand, !outcome) : std::vector<std::string>{};
        }
        case ExprKind::Binary: {
            const ExprBinary& b = cast<ExprBinary>(condition);
            switch (b.op) {
                case TokenType::AND_AND: return outcome ? both(proven(b.left, true), proven(b.right, true)) : std::vector<std::string>{};
                case TokenType::OR_OR: return !outcome ? both(proven(b.left, false), proven(b.right, false)) : std::vector<std::string>{};
                case TokenType::BANG_EQUAL:
                    if (outcome) {
                        if (std::optional<std::string> n = nullTested(b)) return {*n};
                    }
                    return {};
                case TokenType::EQUAL_EQUAL:
                    if (!outcome) {
                        if (std::optional<std::string> n = nullTested(b)) return {*n};
                    }
                    return {};
                default: return {};
            }
        }
        default: return {};
    }
}

std::optional<bool> rightOperandOutcome(const ExprBinary& logical) {
    if (logical.op == TokenType::AND_AND) return true;
    if (logical.op == TokenType::OR_OR) return false;
    return std::nullopt;
}

bool exits(const std::vector<Stmt>& body) {
    if (body.empty()) return false;
    const Stmt& last = body.back();
    switch (last.kind()) {
        case StmtKind::Return:
        case StmtKind::Throw:
        case StmtKind::Break:
        case StmtKind::Continue: return true;
        case StmtKind::If: {
            const StmtIf& i = cast<StmtIf>(last);
            return i.elseBranch && exits(i.thenBranch) && exits(*i.elseBranch);
        }
        default: return false;
    }
}

bool narrowable(const VariableSymbol* symbol) {
    return symbol && !symbol->mutable_ && !symbol->hasStorageEffects && irIs<IrTypeNullable>(symbol->type);
}

}  // namespace OptionalNarrowing
}  // namespace azora
