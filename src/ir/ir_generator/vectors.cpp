// IrGenerator: the SIMD vectors of std.simd. Arithmetic is an IrExprBinary or
// IrExprUnary whose type is the vector; everything else is a call to one of
// the `__simd_*` intrinsics every backend implements (Intrinsics::SIMD_*):
//
//   __simd_splat(x)                  every lane x
//   __simd_make(a, b, …)             the lanes in order
//   __simd_load(values, at)          values[at ..< at + lanes]
//   __simd_store(v, values, at)      the lanes into values[at ..< at + lanes]
//   __simd_lane(v, i)                lane i (a literal i is in range; any other is checked)
//   __simd_with(v, i, x)             v with lane i replaced by x
//   __simd_sum(v)                    the lanes added, halves first
//   __simd_min(a, b), __simd_max     a unless b is smaller (larger), lane by lane
//   __simd_abs, sqrt, floor, ceil, trunc (v)
//   __simd_eq … __simd_ge(a, b)      the comparison's mask
//   __simd_select(mask, a, b)        a where the mask lane is not zero, b elsewhere
//   __simd_any(m), __simd_all(m)     whether some / every lane is not zero
//   __simd_text(v)                   "[a, b, …]", each lane as "${lane}" writes it
#include "ir/ir_generator.h"

#include "base/failure.h"
#include "base/text.h"
#include "frontend/ast_util.h"
#include "ir/mangling.h"

namespace azora {

IrType IrGenerator::vectorCallee(const ExprCall& expr) {
    if (expr.receiver || !expr.typeArgs.empty()) return IrType{};
    const TypeRef* alias = IrTypes::aliases().get(expr.callee);
    const TypeRefNamed* named = alias ? as<TypeRefNamed>(*alias) : nullptr;
    const std::string& name = named ? named->name : expr.callee;
    IrType vector = IrTypes::vectorNamed(name);
    if (!vector || !table.lookupStruct(name)) return IrType{};
    return vector;
}

IrExpr IrGenerator::lowerVectorConstruction(const ExprCall& expr, const IrType& vector) {
    const IrTypeVector& shape = irCast<IrTypeVector>(vector);
    std::vector<IrExpr> args;
    for (const Expr& argument : expr.args) args.push_back(lowerExpr(argument));
    // `Float4(values, at)`: an array and where to start in it.
    if (args.size() == 2 && irIs<IrTypeArray>(typeOf(args[0]))) {
        return call(Intrinsics::SIMD_LOAD, {args[0], coerceToFloat(args[1], IrTypes::intType())}, vector);
    }
    for (IrExpr& lane : args) lane = coerceToFloat(lane, shape.element);
    if (args.size() == 1) return call(Intrinsics::SIMD_SPLAT, std::move(args), vector);
    return call(Intrinsics::SIMD_MAKE, std::move(args), vector);
}

IrExpr IrGenerator::splatTo(const IrExpr& value, const IrType& vector) {
    if (irIs<IrTypeVector>(typeOf(value))) return value;
    return call(Intrinsics::SIMD_SPLAT, {coerceToFloat(value, irCast<IrTypeVector>(vector).element)}, vector);
}

IrExpr IrGenerator::lowerVectorBinary(TokenType op, const IrExpr& left, const IrExpr& right) {
    IrType vector = irIs<IrTypeVector>(typeOf(left)) ? typeOf(left) : typeOf(right);
    // A shift by a lane value shifts every lane by it; any other scalar stands for itself in every lane.
    IrExpr l = splatTo(left, vector);
    IrExpr r = splatTo(right, vector);
    IrBinaryOp binary = lowerBinaryOp(op);
    IrType type = binary == IrBinaryOp::EQ || binary == IrBinaryOp::NEQ ? IrTypes::boolean() : vector;
    return make(arena, IrExprBinary{l, binary, r, type});
}

IrExpr IrGenerator::vectorLane(const IrExpr& vector, const IrExpr& index) {
    return call(Intrinsics::SIMD_LANE, {vector, coerceToFloat(index, IrTypes::intType())}, irCast<IrTypeVector>(typeOf(vector)).element);
}

std::optional<int32_t> IrGenerator::vectorLaneNamed(const std::string& name) {
    if (name == "x") return 0;
    if (name == "y") return 1;
    if (name == "z") return 2;
    if (name == "w") return 3;
    return std::nullopt;
}

IrExpr IrGenerator::lowerVectorMember(const IrExpr& target, const std::string& name) {
    IrType vector = typeOf(target);
    if (std::optional<int32_t> lane = vectorLaneNamed(name)) return vectorLane(target, make(arena, IrExprIntLiteral{*lane}));
    if (name == "sum") return call(Intrinsics::SIMD_SUM, {target}, irCast<IrTypeVector>(vector).element);
    if (name == "any") return call(Intrinsics::SIMD_ANY, {target}, IrTypes::boolean());
    if (name == "all") return call(Intrinsics::SIMD_ALL, {target}, IrTypes::boolean());
    if (name == "abs") return call(Intrinsics::SIMD_ABS, {target}, vector);
    if (name == "sqrt") return call(Intrinsics::SIMD_SQRT, {target}, vector);
    if (name == "floor") return call(Intrinsics::SIMD_FLOOR, {target}, vector);
    if (name == "ceil") return call(Intrinsics::SIMD_CEIL, {target}, vector);
    if (name == "trunc") return call(Intrinsics::SIMD_TRUNC, {target}, vector);
    return IrExpr{};
}

IrExpr IrGenerator::lowerVectorMethod(const IrExpr& target, const std::string& name, const std::vector<Expr>& arguments) {
    IrType vector = typeOf(target);
    std::vector<IrExpr> args;
    for (const Expr& argument : arguments) args.push_back(lowerExpr(argument));
    auto compare = [&](const char* intrinsic) { return call(intrinsic, {target, args[0]}, IrTypes::maskOf(vector)); };
    if (name == "min" && args.size() == 1) return call(Intrinsics::SIMD_MIN, {target, args[0]}, vector);
    if (name == "max" && args.size() == 1) return call(Intrinsics::SIMD_MAX, {target, args[0]}, vector);
    if (name == "clamp" && args.size() == 2) {
        return call(Intrinsics::SIMD_MIN, {call(Intrinsics::SIMD_MAX, {target, args[0]}, vector), args[1]}, vector);
    }
    if (name == "dot" && args.size() == 1) {
        IrExpr product = make(arena, IrExprBinary{target, IrBinaryOp::MUL, args[0], vector});
        return call(Intrinsics::SIMD_SUM, {product}, irCast<IrTypeVector>(vector).element);
    }
    if (name == "equalMask" && args.size() == 1) return compare(Intrinsics::SIMD_EQ);
    if (name == "notEqualMask" && args.size() == 1) return compare(Intrinsics::SIMD_NE);
    if (name == "lessMask" && args.size() == 1) return compare(Intrinsics::SIMD_LT);
    if (name == "lessOrEqualMask" && args.size() == 1) return compare(Intrinsics::SIMD_LE);
    if (name == "greaterMask" && args.size() == 1) return compare(Intrinsics::SIMD_GT);
    if (name == "greaterOrEqualMask" && args.size() == 1) return compare(Intrinsics::SIMD_GE);
    if (name == "select" && args.size() == 2) return call(Intrinsics::SIMD_SELECT, {args[0], target, args[1]}, vector);
    if (name == "store" && args.size() == 2) {
        return call(Intrinsics::SIMD_STORE, {target, args[0], coerceToFloat(args[1], IrTypes::intType())}, IrTypes::unit());
    }
    return IrExpr{};
}

IrStmt IrGenerator::lowerVectorLaneStore(const IrExpr& place, const IrExpr& index, const Expr& value) {
    IrType vector = typeOf(place);
    IrExpr lane = coerceToFloat(lowerExpr(value), irCast<IrTypeVector>(vector).element);
    IrExpr replaced = call(Intrinsics::SIMD_WITH, {place, coerceToFloat(index, IrTypes::intType()), lane}, vector);
    if (const IrExprVar* variable = as<IrExprVar>(place)) return make(arena, IrStmtAssignment{variable->name, replaced});
    if (const IrExprMember* member = as<IrExprMember>(place)) return make(arena, IrStmtMemberAssign{member->target, member->name, replaced});
    if (const IrExprIndex* element = as<IrExprIndex>(place)) return make(arena, IrStmtIndexAssign{element->target, element->index, replaced});
    fail("a lane is written in a vector held in a variable, a field or an element");
}

}  // namespace azora
