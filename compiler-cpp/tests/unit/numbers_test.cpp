// The software integer the interpreter computes wide values with, checked
// against the hardware where it can hold the answer and against known values
// where it cannot; and the binary128 nearest what a `Quad` literal says, whose
// encodings are what strtof128 answers for the same text.
#include "unit.h"

#include "backend/binary128.h"
#include "backend/wide_int.h"

#include <cstdint>
#include <cstdio>
#include <limits>

using namespace azora;

namespace {

WideInt w(int64_t value, int32_t bits = 128, bool isSigned = true) { return WideInt::of(value, bits, isSigned); }

std::string hex(const std::string& text) {
    std::optional<Binary128::Bits> bits = Binary128::encode(text);
    if (!bits) return "none";
    char out[33];
    std::snprintf(out, sizeof out, "%016llX%016llX", (unsigned long long)bits->high, (unsigned long long)bits->low);
    return out;
}

}  // namespace

TEST(itAgreesWithTheHardwareAtSixtyFourBits) {
    const int64_t max = std::numeric_limits<int64_t>::max();
    const int64_t min = std::numeric_limits<int64_t>::min();
    const std::pair<int64_t, int64_t> cases[] = {{0, 1}, {1, 1}, {-1, 1}, {7, 3}, {-7, 3}, {7, -3}, {-7, -3}, {max, 3}, {min, 7}, {123456789, 1000}};
    for (auto [a, b] : cases) {
        WideInt left = w(a, 64), right = w(b, 64);
        EXPECT_EQ(a + b, left.plus(right).toLong());
        EXPECT_EQ(a - b, left.minus(right).toLong());
        EXPECT_EQ(a * b, left.times(right).toLong());
        EXPECT_EQ(a / b, left.div(right).toLong());
        EXPECT_EQ(a % b, left.rem(right).toLong());
        EXPECT_EQ(a < b ? -1 : (a == b ? 0 : 1), left.compareTo(right));
    }
}

TEST(itWrapsAtItsWidthLikeTheHardwareDoes) {
    EXPECT_EQ((int64_t)-128, w(127, 8).plus(w(1, 8)).toLong());
    EXPECT_EQ((int64_t)255, w(-1, 8, false).toLong());
    EXPECT_EQ("255", w(-1, 8, false).toString());
    EXPECT_EQ("-1", w(-1, 8).toString());
}

TEST(itHoldsTheLimitsOfEveryNamedWidth) {
    WideInt centMax = WideInt::parse("170141183460469231731687303715884105727", 128, true);
    EXPECT_EQ("170141183460469231731687303715884105727", centMax.toString());
    EXPECT_EQ("-170141183460469231731687303715884105728", centMax.plus(w(1)).toString());
    WideInt ucentMax = WideInt::parse("340282366920938463463374607431768211455", 128, false);
    EXPECT_EQ("340282366920938463463374607431768211455", ucentMax.toString());
    EXPECT_EQ("0", ucentMax.plus(w(1, 128, false)).toString());
}

TEST(itMultipliesPastWhatALongHolds) {
    WideInt twoToThe64 = WideInt::parse("18446744073709551616", 256, true);
    EXPECT_EQ("340282366920938463463374607431768211456", twoToThe64.times(twoToThe64).toString());
}

TEST(itDividesPastWhatALongHolds) {
    WideInt big = WideInt::parse("340282366920938463463374607431768211456", 256, true);
    WideInt small = WideInt::parse("18446744073709551616", 256, true);
    EXPECT_EQ("18446744073709551616", big.div(small).toString());
    EXPECT_EQ("0", big.rem(small).toString());
    EXPECT_EQ("1", big.plus(w(1, 256)).rem(small).toString());
}

TEST(itShiftsWithTheSignItsTypeStates) {
    EXPECT_EQ((int64_t)-1, w(-1, 64).shiftedRight(10).toLong());
    EXPECT_EQ("18446744073709551615", w(-1, 64, false).shiftedRight(0).toString());
    EXPECT_EQ("1", WideInt::parse("18446744073709551616", 128, true).shiftedRight(64).toString());
    EXPECT_EQ("18446744073709551616", w(1).shiftedLeft(64).toString());
}

TEST(itMasksTheBitsAboveItsWidth) {
    // `Int<7>` holds -64 … 63.
    EXPECT_EQ((int64_t)-64, w(63, 7).plus(w(1, 7)).toLong());
    EXPECT_EQ((int64_t)63, w(63, 7).toLong());
    EXPECT(w(-1, 7).isNegative());
}

TEST(itParsesEveryBaseTheLexerAccepts) {
    EXPECT_EQ("255", WideInt::parse("0xFF", 128, true).toString());
    EXPECT_EQ("10", WideInt::parse("0b1010", 128, true).toString());
    EXPECT_EQ("63", WideInt::parse("0o77", 128, true).toString());
    EXPECT_EQ("1000000", WideInt::parse("1_000_000", 128, true).toString());
    EXPECT_EQ("-42", WideInt::parse("-42", 128, true).toString());
}

TEST(aWidthCanBeReadAtAnother) {
    EXPECT_EQ("-1", w(-1, 8).at(128, true).toString());
    EXPECT_EQ("255", w(-1, 8).at(128, false).at(8, false).toString());
}

TEST(theLimitsOfAQuad) {
    EXPECT_EQ("7FFEFFFFFFFFFFFFFFFFFFFFFFFFFFFF", hex("1.18973149535723176508575932662800702E4932"));
    EXPECT_EQ("00010000000000000000000000000000", hex("3.36210314311209350626267781732175260E-4932"));
    EXPECT_EQ("7FFF0000000000000000000000000000", hex("1.2E4932"));
    EXPECT_EQ("FFFF0000000000000000000000000000", hex("-2E5000"));
}

TEST(oneIsExactAndZeroKeepsItsSign) {
    EXPECT_EQ("3FFF0000000000000000000000000000", hex("1."));
    EXPECT_EQ("BFFF0000000000000000000000000000", hex("-1.0"));
    EXPECT_EQ("40000000000000000000000000000000", hex("2."));
    EXPECT_EQ("00000000000000000000000000000000", hex("0."));
    EXPECT_EQ("80000000000000000000000000000000", hex("-0.0"));
    EXPECT_EQ("00000000000000000000000000000000", hex("0.000E12"));
}

TEST(aQuadGetsAllOneHundredThirteenBits) {
    EXPECT_EQ("3FFB999999999999999999999999999A", hex("0.1"));
    EXPECT_EQ("403F0000000000000001000000000000", hex("18446744073709551617."));
}

TEST(quadTiesGoToEvenAndSmallerValuesToZero) {
    EXPECT_EQ("00000000000000000000000000000001", hex("6.475175119438025110924438958227646552E-4966"));
    EXPECT_EQ("00000000000000000000000000000000", hex("3.2E-4966"));
    EXPECT_EQ("00000000000000000000000000000001", hex("4.9E-4966"));
    EXPECT_EQ("00000000000000000000000000000000", hex("1E-5000"));
    EXPECT_EQ("80000000000000000000000000000000", hex("-1E-99999"));
}

TEST(aQuadReadsOnlyDecimalFloats) {
    for (const char* text : {"0x1p4", "12f", "", "1.0E"}) EXPECT_EQ("none", hex(text));
    EXPECT_EQ(hex("1000000."), hex("1_000_000."));
    EXPECT_EQ(hex("0.5"), hex(".5"));
}
