// The text of range steps (see step_text.h).
#include "semantic/step_text.h"

#include "base/numbers.h"
#include "base/text.h"

namespace azora {

std::string stepText(const Expr& expr) {
    switch (expr.kind()) {
        case ExprKind::IntLiteral: {
            const ExprIntLiteral& literal = cast<ExprIntLiteral>(expr);
            if (literal.magnitude) return *literal.magnitude;
            if (literal.text) return *literal.text;
            return str(literal.value);
        }
        case ExprKind::DoubleLiteral: {
            const ExprDoubleLiteral& literal = cast<ExprDoubleLiteral>(expr);
            return literal.text ? *literal.text : doubleText(literal.value);
        }
        case ExprKind::Identifier: return substringAfterLast(cast<ExprIdentifier>(expr).name, "__");
        case ExprKind::Grouping: return "(" + stepText(cast<ExprGrouping>(expr).expr) + ")";
        case ExprKind::Unary: {
            const ExprUnary& unary = cast<ExprUnary>(expr);
            return unary.op == TokenType::MINUS ? "-" + stepText(unary.operand) : "…";
        }
        case ExprKind::Member: {
            const ExprMember& member = cast<ExprMember>(expr);
            return stepText(member.target) + "." + member.name;
        }
        case ExprKind::Call: {
            const ExprCall& call = cast<ExprCall>(expr);
            std::vector<std::string> args;
            for (const Expr& arg : call.args) args.push_back(stepText(arg));
            return substringAfterLast(call.callee, "__") + "(" + join(args, ", ") + ")";
        }
        default: return "…";
    }
}

}  // namespace azora
