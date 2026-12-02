// Import placement (see import_edit_planner.h).
#include "diagnostics/import_edit_planner.h"

#include "base/text.h"

#include <algorithm>
#include <vector>

namespace azora {

namespace {

/** One `import` line: its start, where its clause ends, its indentation and its clause. */
struct ImportLine {
    int32_t start = 0;
    int32_t end = 0;
    std::string indent;
    std::string clause;
};

bool isBlankChar(char16_t c) { return c == u' ' || c == u'\t'; }
bool isLineBreak(char16_t c) { return c == u'\n' || c == u'\r'; }

/** Whether a line starts at [at]: the text's start, or after a line terminator (not between `\r` and `\n`), never at the end. */
bool lineStartsAt(const std::u16string& text, size_t at) {
    if (at >= text.size()) return false;
    if (at == 0) return true;
    char16_t previous = text[at - 1];
    if (previous != u'\n' && previous != u'\r' && previous != u' ' && previous != u' ' && previous != u'\u0085') return false;
    return !(previous == u'\r' && text[at] == u'\n');
}

bool startsWithAt(const std::u16string& text, size_t at, std::u16string_view word) {
    return text.size() - std::min(at, text.size()) >= word.size() && std::u16string_view(text).substr(at, word.size()) == word;
}

/**
 * After a keyword at [at]: blanks, then the rest of the line. The rest is what
 * follows the blanks; when nothing does, the last of two or more blanks is the
 * rest. Returns the rest's [start, end), or none.
 */
std::optional<std::pair<size_t, size_t>> blanksThenRest(const std::u16string& text, size_t at) {
    size_t blanksEnd = at;
    while (blanksEnd < text.size() && isBlankChar(text[blanksEnd])) blanksEnd++;
    size_t blanks = blanksEnd - at;
    if (blanks == 0) return std::nullopt;
    size_t restEnd = blanksEnd;
    while (restEnd < text.size() && !isLineBreak(text[restEnd])) restEnd++;
    if (restEnd > blanksEnd) return std::pair{blanksEnd, restEnd};
    if (blanks >= 2) return std::pair{blanksEnd - 1, blanksEnd};
    return std::nullopt;
}

/** Every `import` line: indentation, `import`, blanks, then the clause to the line's end. */
std::vector<ImportLine> importLines(const std::u16string& text) {
    std::vector<ImportLine> out;
    size_t at = 0;
    while (at <= text.size()) {
        if (lineStartsAt(text, at)) {
            size_t keyword = at;
            while (keyword < text.size() && isBlankChar(text[keyword])) keyword++;
            if (startsWithAt(text, keyword, u"import")) {
                if (auto rest = blanksThenRest(text, keyword + 6)) {
                    ImportLine line;
                    line.start = (int32_t)at;
                    line.end = (int32_t)rest->second;
                    line.indent = encodeUtf8(std::u16string_view(text).substr(at, keyword - at));
                    line.clause = encodeUtf8(std::u16string_view(text).substr(rest->first, rest->second - rest->first));
                    out.push_back(std::move(line));
                    at = rest->second;
                    continue;
                }
            }
        }
        at++;
    }
    return out;
}

/** Where the first module header line (`module m`, `export module m`, `exposed module m`) ends, or none. */
std::optional<size_t> moduleHeaderEnd(const std::u16string& text) {
    for (size_t at = 0; at < text.size(); at++) {
        if (!lineStartsAt(text, at)) continue;
        size_t keyword = at;
        while (keyword < text.size() && isBlankChar(text[keyword])) keyword++;
        for (std::u16string_view prefix : {std::u16string_view(u"export"), std::u16string_view(u"exposed")}) {
            if (!startsWithAt(text, keyword, prefix)) continue;
            size_t after = keyword + prefix.size();
            size_t blanksEnd = after;
            while (blanksEnd < text.size() && isBlankChar(text[blanksEnd])) blanksEnd++;
            if (blanksEnd > after && startsWithAt(text, blanksEnd, u"module")) {
                keyword = blanksEnd;
                break;
            }
        }
        if (!startsWithAt(text, keyword, u"module")) continue;
        if (auto rest = blanksThenRest(text, keyword + 6)) return rest->second;
    }
    return std::nullopt;
}

bool isIdentifier(const std::string& value) {
    if (value.empty()) return false;
    for (size_t i = 0; i < value.size(); i++) {
        char c = value[i];
        bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
        if (!letter && !(i > 0 && c >= '0' && c <= '9')) return false;
    }
    return true;
}

/** `module::{names}` as a whole: the module and the names' text, or none. */
std::optional<std::pair<std::string, std::string>> selection(const std::string& clause) {
    size_t colon = clause.find(':');
    if (colon == std::string::npos || colon == 0) return std::nullopt;
    if (clause.compare(colon, 3, "::{") != 0) return std::nullopt;
    size_t close = clause.find('}', colon + 3);
    if (close == std::string::npos || close != clause.size() - 1) return std::nullopt;
    return std::pair{clause.substr(0, colon), clause.substr(colon + 3, close - colon - 3)};
}

std::vector<std::string> splitSelection(const std::string& value) {
    std::vector<std::string> names;
    for (const std::string& part : split(value, ",")) {
        std::string name = trim(part);
        if (!name.empty()) names.push_back(name);
    }
    return names;
}

bool reaches(const std::string& clauseWithComment, const std::string& module, const std::optional<std::string>& symbol) {
    std::string clause = trim(substringBefore(clauseWithComment, "//"));
    if (clause == module || clause == module + "::*") return true;
    if (!symbol) return false;
    if (clause == module + "::" + *symbol || clause == module + "." + *symbol) return true;
    auto selected = selection(clause);
    if (!selected || selected->first != module) return false;
    for (const std::string& name : splitSelection(selected->second)) {
        if (name == *symbol || name == "*") return true;
    }
    return false;
}

std::optional<PlannedImportEdit> joinSelection(const ImportLine& line, const std::string& module, const std::string& symbol) {
    std::string clause = trim(substringBefore(line.clause, "//"));
    std::string singlePrefix = module + "::";
    if (startsWith(clause, singlePrefix) && !startsWith(clause, singlePrefix + "{") && !contains(clause, " as ") &&
        !contains(clause, " without ")) {
        std::string current = trim(removePrefix(clause, singlePrefix));
        if (isIdentifier(current)) {
            return PlannedImportEdit{line.start, line.end, line.indent + "import " + module + "::{" + current + ", " + symbol + "}"};
        }
    }
    auto selected = selection(clause);
    if (!selected || selected->first != module || contains(selected->second, "without ")) return std::nullopt;
    std::vector<std::string> names = splitSelection(selected->second);
    for (const std::string& name : names) {
        if (!isIdentifier(name)) return std::nullopt;
    }
    names.push_back(symbol);
    return PlannedImportEdit{line.start, line.end, line.indent + "import " + module + "::{" + join(names, ", ") + "}"};
}

std::string baseOf(const std::string& clause) {
    std::string base = substringBefore(trim(substringBefore(clause, "//")), "::");
    while (!base.empty() && (base.back() == '.' || base.back() == ':')) base.pop_back();
    return base;
}

/** Where a first import goes: after the module header line and the blank lines below it, or the text's start. */
size_t headerEnd(const std::u16string& text) {
    std::optional<size_t> header = moduleHeaderEnd(text);
    if (!header) return 0;
    size_t newline = text.find(u'\n', *header);
    size_t at = newline == std::u16string::npos ? text.size() : newline + 1;
    while (at < text.size() && text[at] == u'\n') at++;
    return at;
}

}  // namespace

namespace ImportEditPlanner {

std::optional<PlannedImportEdit> plan(const std::string& source, const std::string& module, const std::optional<std::string>& symbol) {
    std::u16string text = decodeWtf8(source);
    std::vector<ImportLine> imports = importLines(text);
    for (const ImportLine& line : imports) {
        if (reaches(trim(line.clause), module, symbol)) return std::nullopt;
    }
    if (symbol) {
        for (const ImportLine& line : imports) {
            if (auto joined = joinSelection(line, module, *symbol)) return joined;
        }
    }

    std::string path = symbol ? module + "::" + *symbol : module;
    std::string line = "import " + path;
    if (imports.empty()) {
        size_t at = headerEnd(text);
        std::u16string_view view(text);
        bool leadingBlank = at == 0 || (at >= 2 && view.substr(at - 2, 2) == u"\n\n");
        bool trailingBreak = at >= text.size() || text[at] == u'\n';
        return PlannedImportEdit{(int32_t)at, (int32_t)at, std::string(leadingBlank ? "" : "\n") + line + "\n" + (trailingBreak ? "" : "\n")};
    }

    std::vector<std::string> bases;
    for (const ImportLine& entry : imports) bases.push_back(baseOf(entry.clause));
    bool sorted = std::is_sorted(bases.begin(), bases.end(), [](const std::string& a, const std::string& b) { return compareUtf16(a, b) < 0; });
    if (sorted) {
        for (size_t i = 0; i < imports.size(); i++) {
            if (compareUtf16(bases[i], module) > 0) return PlannedImportEdit{imports[i].start, imports[i].start, imports[i].indent + line + "\n"};
        }
    }
    const ImportLine& last = imports.back();
    size_t newline = text.find(u'\n', (size_t)last.end);
    size_t lineEnd = newline == std::u16string::npos ? text.size() : newline + 1;
    std::string prefix = lineEnd == text.size() && (text.empty() || text.back() != u'\n') ? "\n" : "";
    return PlannedImportEdit{(int32_t)lineEnd, (int32_t)lineEnd, prefix + last.indent + line + "\n"};
}

}  // namespace ImportEditPlanner

}  // namespace azora
