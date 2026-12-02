// Decimal text to binary128, correctly rounded (ties to even).
#include "backend/binary128.h"

#include "backend/wide_int.h"
#include "base/chars.h"
#include "base/text.h"

#include <algorithm>

namespace azora {
namespace Binary128 {

namespace {

/** binary128: 113 significand bits, a 15-bit exponent, bias 16383. */
constexpr int32_t PRECISION = 113;
constexpr int32_t FRACTION_BITS = PRECISION - 1;
constexpr int32_t MAX_EXPONENT = 16383;
constexpr int32_t MIN_EXPONENT = -16382;
constexpr int32_t BIAS = 16383;
/** The exponent field of an infinity or a NaN, all ones. */
constexpr int64_t INFINITE_EXPONENT = 0x7fffLL;
/** The scale of the smallest subnormal, `2^-16494`. */
constexpr int32_t SUBNORMAL_SHIFT = FRACTION_BITS - MIN_EXPONENT;
/** Digits kept from a literal, far past the 35 that 113 bits can tell apart. */
constexpr int32_t KEPT_DIGITS = 1200;
/** Decimal magnitudes outside binary128 by a wide margin. */
constexpr int32_t CERTAIN_OVERFLOW = 4940;
constexpr int32_t CERTAIN_UNDERFLOW = -5010;

constexpr int64_t SIGN_BIT = (int64_t)(1ULL << 63);

/** `this` raised to [exponent], by squaring. [one] is the width's `1`. */
WideInt raisedTo(const WideInt& self, int32_t exponent, const WideInt& one) {
    WideInt result = one;
    WideInt base = self;
    int32_t remaining = exponent;
    while (remaining > 0) {
        if ((remaining & 1) == 1) result = result.times(base);
        remaining = remaining >> 1;
        if (remaining > 0) base = base.times(base);
    }
    return result;
}

/** A division taken at a scale, keeping the divisor the remainder is against. */
struct Divided {
    WideInt quotient;
    WideInt remainder;
    WideInt divisor;
};

/** `numerator × 2^shift / denominator`, exactly. */
Divided divide(const WideInt& numerator, const WideInt& denominator, int32_t shift) {
    WideInt scaledNumerator = shift > 0 ? numerator.shiftedLeft(shift) : numerator;
    WideInt divisor = shift < 0 ? denominator.shiftedLeft(-shift) : denominator;
    auto [quotient, remainder] = scaledNumerator.divideAndRemainder(divisor);
    return Divided{quotient, remainder, divisor};
}

/** The quotient's top PRECISION bits, rounded to nearest and ties to even. */
Bits round(const WideInt& numerator, const WideInt& denominator, const WideInt& one, int64_t sign) {
    int32_t shift = FRACTION_BITS - (numerator.bitLength() - denominator.bitLength());
    bool subnormal = shift > SUBNORMAL_SHIFT;
    if (subnormal) shift = SUBNORMAL_SHIFT;

    Divided divided = divide(numerator, denominator, shift);
    if (!subnormal) {
        // At most one step: the estimate is never more than a bit out.
        if (divided.quotient.bitLength() > PRECISION) {
            divided = divide(numerator, denominator, --shift);
        } else if (divided.quotient.bitLength() < PRECISION) {
            divided = divide(numerator, denominator, ++shift);
        }
    }

    WideInt significand = divided.quotient;
    WideInt twiceRemainder = divided.remainder.shiftedLeft(1);
    int toward = twiceRemainder.compareTo(divided.divisor);
    bool odd = !significand.andWith(one).isZero();
    if (toward > 0 || (toward == 0 && odd)) significand = significand.plus(one);

    int32_t exponent = FRACTION_BITS - shift;
    // Rounding up can carry into a new leading bit.
    if (!subnormal && significand.bitLength() > PRECISION) {
        significand = significand.shiftedRight(1);
        exponent++;
    }
    if (!subnormal && exponent > MAX_EXPONENT) return Bits{sign | (int64_t)((uint64_t)INFINITE_EXPONENT << 48), 0};

    int32_t biased = !subnormal ? exponent + BIAS : significand.bitLength() > FRACTION_BITS ? 1 : 0;
    int64_t fractionHigh = significand.shiftedRight(64).toLong() & 0xFFFFFFFFFFFFLL;
    return Bits{sign | (int64_t)((uint64_t)(int64_t)biased << 48) | fractionHigh, significand.toLong()};
}

/** A width that holds every intermediate, rounded up to whole limbs. */
int32_t widthFor(int32_t digits, int32_t power) {
    int32_t needed = digits * 4 + power * 10 / 3 + SUBNORMAL_SHIFT + PRECISION + 64;
    return (needed + 31) / 32 * 32;
}

/** A literal's sign, significant digits, and the power of ten they scale by. */
struct Decimal {
    bool negative = false;
    std::string digits;
    int32_t exponent = 0;

    /** The same value with at most KEPT_DIGITS digits. */
    std::pair<std::string, int32_t> truncated() const {
        if ((int32_t)digits.size() <= KEPT_DIGITS) return {digits, exponent};
        std::string kept = digits.substr(0, KEPT_DIGITS);
        std::string dropped = digits.substr(KEPT_DIGITS);
        if (std::all_of(dropped.begin(), dropped.end(), [](char c) { return c == '0'; })) {
            return {kept, exponent + (int32_t)dropped.size()};
        }
        return {kept + "1", exponent + (int32_t)dropped.size() - 1};
    }
};

/** The parts of a decimal float literal, or none for anything else. */
std::optional<Decimal> parse(const std::string& text) {
    std::u16string body = decodeWtf8(replaceAll(trim(text), "_", ""));
    if (body.empty()) return std::nullopt;
    size_t index = 0;
    bool negative = false;
    if (body[0] == u'-') {
        negative = true;
        index++;
    } else if (body[0] == u'+') {
        index++;
    }

    std::u16string mantissa;
    int32_t fractionDigits = 0;
    bool sawPoint = false;
    bool sawDigit = false;
    while (index < body.size()) {
        char16_t c = body[index];
        if (isDigit(c)) {
            mantissa.push_back(c);
            if (sawPoint) fractionDigits++;
            sawDigit = true;
            index++;
        } else if (c == u'.' && !sawPoint) {
            sawPoint = true;
            index++;
        } else {
            break;
        }
    }
    if (!sawDigit) return std::nullopt;

    int64_t exponent = 0;
    if (index < body.size() && (body[index] == u'e' || body[index] == u'E')) {
        index++;
        bool exponentNegative = false;
        if (index < body.size() && (body[index] == u'+' || body[index] == u'-')) {
            exponentNegative = body[index] == u'-';
            index++;
        }
        if (index >= body.size() || !isDigit(body[index])) return std::nullopt;
        while (index < body.size() && isDigit(body[index])) {
            exponent = std::min<int64_t>(exponent * 10 + ((int32_t)body[index] - (int32_t)u'0'), 1000000LL);
            index++;
        }
        if (exponentNegative) exponent = -exponent;
    }
    // A suffix, a hex literal, anything else: not a decimal float.
    if (index != body.size()) return std::nullopt;

    size_t firstNonZero = 0;
    while (firstNonZero < mantissa.size() && mantissa[firstNonZero] == u'0') firstNonZero++;
    return Decimal{negative, encodeUtf8(mantissa.substr(firstNonZero)), (int32_t)exponent - fractionDigits};
}

}  // namespace

std::optional<Bits> encode(const std::string& text) {
    std::optional<Decimal> decimal = parse(text);
    if (!decimal) return std::nullopt;
    int64_t sign = decimal->negative ? SIGN_BIT : 0;
    if (decimal->digits.empty()) return Bits{sign, 0};

    auto [digits, exponent] = decimal->truncated();
    int32_t magnitude = u16len(digits) + exponent;
    if (magnitude > CERTAIN_OVERFLOW) return Bits{sign | (int64_t)((uint64_t)INFINITE_EXPONENT << 48), 0};
    if (magnitude < CERTAIN_UNDERFLOW) return Bits{sign, 0};

    // The value is `digits × 10^exponent`, a ratio of two exact integers.
    int32_t power = exponent >= 0 ? exponent : -exponent;
    int32_t width = widthFor(u16len(digits), power);
    WideInt ten = WideInt::of(10, width, false);
    WideInt one = WideInt::of(1, width, false);
    WideInt scale = raisedTo(ten, power, one);
    WideInt numerator = exponent >= 0 ? WideInt::parse(digits, width, false).times(scale) : WideInt::parse(digits, width, false);
    WideInt denominator = exponent >= 0 ? one : scale;

    return round(numerator, denominator, one, sign);
}

}  // namespace Binary128
}  // namespace azora
