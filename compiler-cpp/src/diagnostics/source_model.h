// Source texts as tooling sees them: units, spans and positions.
//
// A text offset counts UTF-16 code units, the unit editors and the analysis
// protocol exchange. A position's character counts the units of the encoding
// it is asked in: UTF-16, UTF-8 bytes or code points.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azora {

enum class SourceKind : uint8_t { USER, WORKSPACE_LIBRARY, STANDARD_LIBRARY, GENERATED, VIRTUAL };

/** One source text an analysis reads, under the id its spans name it by. */
struct SourceUnit {
    std::string id;
    std::string uri;
    std::string displayPath;
    std::string text;
    /** The editor's document version, when an editor supplied the text. */
    std::optional<int64_t> version;
    SourceKind kind = SourceKind::USER;
};

/**
 * The text [start, endExclusive) of the source [source], in UTF-16 units.
 * Every span the compiler makes locates text the author wrote.
 */
struct SourceSpan {
    std::string source;
    int32_t start = 0;
    int32_t endExclusive = 0;

    bool operator==(const SourceSpan&) const = default;

    /** A span, failing IllegalArgument when it starts before the text or ends before it starts. */
    static SourceSpan of(std::string source, int32_t start, int32_t endExclusive);
};

/** A zero-based line and character. */
struct SourcePosition {
    int32_t line = 0;
    int32_t character = 0;

    /** A position, failing IllegalArgument for a negative line or character. */
    static SourcePosition of(int32_t line, int32_t character);
};

struct SourceRange {
    SourcePosition start;
    SourcePosition end;
};

enum class PositionEncoding : uint8_t { UTF16, UTF8, UTF32 };

/** Converts between offsets and positions in one text. A line ends at `\n`; a `\r` before it is not on the line. */
struct StringLineIndex {
    explicit StringLineIndex(const std::string& text);

    /** The position of [offset], clamped into the text. */
    SourcePosition position(int32_t offset, PositionEncoding encoding = PositionEncoding::UTF16) const;
    /** The offset of [position], or none when it is past its line or splits a character. */
    std::optional<int32_t> offset(SourcePosition position, PositionEncoding encoding = PositionEncoding::UTF16) const;

    std::u16string text;
    /** The offset each line starts at. */
    std::vector<int32_t> starts;
};

}  // namespace azora
