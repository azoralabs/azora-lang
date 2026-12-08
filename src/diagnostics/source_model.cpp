// Source units, spans and positions (see source_model.h).
#include "diagnostics/source_model.h"

#include "base/chars.h"
#include "base/failure.h"
#include "base/text.h"

#include <algorithm>

namespace azora {

namespace {

/** The code point at [index] and how many units it takes: a surrogate pair is one code point. */
std::pair<uint32_t, int32_t> codePointAt(const std::u16string& value, size_t index) {
    char16_t first = value[index];
    if (isHighSurrogate(first) && index + 1 < value.size() && isLowSurrogate(value[index + 1])) {
        uint32_t high = (uint32_t)first - 0xd800;
        uint32_t low = (uint32_t)value[index + 1] - 0xdc00;
        return {0x10000 + (high << 10) + low, 2};
    }
    return {first, 1};
}

/** How many units of [encoding] [codePoint] takes. */
int32_t encodedCodePointLength(uint32_t codePoint, PositionEncoding encoding) {
    switch (encoding) {
        case PositionEncoding::UTF16: return codePoint > 0xffff ? 2 : 1;
        case PositionEncoding::UTF8:
            if (codePoint <= 0x7f) return 1;
            if (codePoint <= 0x7ff) return 2;
            if (codePoint <= 0xffff) return 3;
            return 4;
        case PositionEncoding::UTF32: return 1;
    }
    unreachable("encodedCodePointLength");
}

/** How many units of [encoding] the text [from, to) takes; a lone surrogate is one `?` byte in UTF-8. */
int32_t encodedLength(const std::u16string& text, size_t from, size_t to, PositionEncoding encoding) {
    if (encoding == PositionEncoding::UTF16) return (int32_t)(to - from);
    int32_t count = 0;
    size_t index = from;
    while (index < to) {
        auto [codePoint, width] = codePointAt(text, index);
        if (index + (size_t)width > to) width = 1, codePoint = text[index];
        if (encoding == PositionEncoding::UTF32) {
            count++;
        } else if (codePoint >= 0xd800 && codePoint <= 0xdfff) {
            count++;
        } else {
            count += encodedCodePointLength(codePoint, encoding);
        }
        index += (size_t)width;
    }
    return count;
}

}  // namespace

SourceSpan SourceSpan::of(std::string source, int32_t start, int32_t endExclusive) {
    if (start < 0) failWith(FailureKind::IllegalArgument, "source span start must be non-negative");
    if (endExclusive < start) failWith(FailureKind::IllegalArgument, "source span end must not precede its start");
    return SourceSpan{std::move(source), start, endExclusive};
}

SourcePosition SourcePosition::of(int32_t line, int32_t character) {
    if (line < 0 || character < 0) failWith(FailureKind::IllegalArgument, "Failed requirement.");
    return SourcePosition{line, character};
}

StringLineIndex::StringLineIndex(const std::string& source) : text(decodeWtf8(source)) {
    starts.push_back(0);
    for (size_t index = 0; index < text.size(); index++) {
        if (text[index] == u'\n') starts.push_back((int32_t)index + 1);
    }
}

SourcePosition StringLineIndex::position(int32_t offset, PositionEncoding encoding) const {
    int32_t safe = std::clamp(offset, 0, (int32_t)text.size());
    int32_t low = 0;
    int32_t high = (int32_t)starts.size() - 1;
    while (low <= high) {
        int32_t mid = (int32_t)((uint32_t)(low + high) >> 1);
        if (starts[(size_t)mid] <= safe) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    int32_t line = std::max(high, 0);
    return SourcePosition::of(line, encodedLength(text, (size_t)starts[(size_t)line], (size_t)safe, encoding));
}

std::optional<int32_t> StringLineIndex::offset(SourcePosition position, PositionEncoding encoding) const {
    if (position.line < 0 || (size_t)position.line >= starts.size()) return std::nullopt;
    int32_t lineStart = starts[(size_t)position.line];
    int32_t lineEnd = (size_t)position.line + 1 < starts.size() ? starts[(size_t)position.line + 1] - 1 : (int32_t)text.size();
    if (lineEnd > lineStart && text[(size_t)lineEnd - 1] == u'\r') lineEnd--;
    int32_t cursor = lineStart;
    int32_t units = 0;
    while (cursor < lineEnd && units < position.character) {
        auto [codePoint, width] = codePointAt(text, (size_t)cursor);
        int32_t encoded = encodedCodePointLength(codePoint, encoding);
        if (units + encoded > position.character) return std::nullopt;
        units += encoded;
        cursor += width;
    }
    if (units == position.character) return cursor;
    return std::nullopt;
}

}  // namespace azora
