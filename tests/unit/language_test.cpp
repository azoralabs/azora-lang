// Small pieces of the language's front half on their own: the symbols
// constructors are emitted under, how a reference is spelled, the values a
// descending range spans, and a compilation a program stops itself.
#include "unit.h"

#include "base/arena.h"
#include "driver/compiler.h"
#include "frontend/ast_util.h"
#include "ir/mangling.h"
#include "semantic/constraints.h"

#include <cstdint>

using namespace azora;

namespace {

Arena arena;

template <class T>
T* node(T value) {
    return make(arena, std::move(value));
}

TypeRef named(const std::string& name) {
    TypeRefNamed ref;
    ref.name = name;
    return node(std::move(ref));
}

Expr integer(int64_t value) {
    ExprIntLiteral literal;
    literal.value = value;
    literal.line = 1;
    return node(std::move(literal));
}

using Values = std::vector<int64_t>;

}  // namespace

TEST(aRepeatedConstructorIsNotAPlainOneOfTheSameArity) {
    // `() * count` and `(initial: Int)` are both one written argument.
    EXPECT(ctorSymbol("Buffer", 1, true, true) != ctorSymbol("Buffer", 1, false, true));
    EXPECT(ctorSymbol("Buffer", 1, true, true) != ctorSymbol("Buffer", 2, true, true));
}

TEST(aTypesOnlyConstructorHasThePlainSymbol) {
    EXPECT_EQ("Buffer_ctor", ctorSymbol("Buffer", 1, false, false));
    EXPECT_EQ("Buffer_ctor", ctorSymbol("Buffer", 2, true, false));
}

TEST(aBackendRecognisesEitherSpellingOfAnIntrinsic) {
    EXPECT(symbolDenotes("println", "println"));
    EXPECT(symbolDenotes("__a_println", "println"));
    EXPECT(symbolDenotes("a__println", "println"));
    // A method symbol is `Type_member` and must not be mistaken for one.
    EXPECT(!symbolDenotes("Compare_isLess", "isLess"));
}

TEST(aBorrowsOriginsStandBetweenBars) {
    EXPECT_EQ("String&|self|", toString(TypeRef(node(TypeRefReference{RefKind::BORROWED, named("String"), {"self"}}))));
    EXPECT_EQ("Buffer!|source, fallback|", toString(TypeRef(node(TypeRefReference{RefKind::MUTABLE, named("Buffer"), {"source", "fallback"}}))));
}

TEST(descendingRangesAndConstraintsShareTheirBounds) {
    ExprRange range;
    range.from = integer(3);
    range.to = integer(0);
    range.inclusive = true;
    range.line = 1;
    range.descending = true;
    EXPECT_EQ((Values{2, 1, 0}), constantProgression(range, 3, 0));
    EXPECT_EQ(Values{}, constantProgression(range, INT64_MIN, INT64_MIN));
    EXPECT_EQ(Values{INT64_MIN}, constantProgression(range, INT64_MIN + 1, INT64_MIN));
    ExprRange* written = node(range);
    for (int64_t value = 0; value <= 3; value++) {
        ExprInCheck check;
        check.value = integer(value);
        check.collection = written;
        check.line = 1;
        ConstraintEvaluator::Outcome outcome = ConstraintEvaluator::evaluate(arena, node(check), {}, nullptr);
        EXPECT(outcome.kind == (value < 3 ? ConstraintEvaluator::Outcome::Kind::Satisfied : ConstraintEvaluator::Outcome::Kind::Violated));
    }
}

TEST(anInlinePanicStopsTheCompilation) {
    std::optional<std::string> message = unit::failureOf([] {
        Arena own;
        Compiler().compile(own, "import std.io\nfunc main() {\n    inline {\n        inline panic \"compile-time boom\"\n    }\n}", false);
    });
    EXPECT_IN("inline panic", message.value_or(""));
    EXPECT_IN("compile-time boom", message.value_or(""));
}
