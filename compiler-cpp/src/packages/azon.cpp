// See azon.h.
#include "packages/azon.h"

#include "base/chars.h"
#include "base/numbers.h"
#include "base/text.h"

#include <algorithm>

namespace azora {

const AzonMember* AzonValue::member(const std::string& key) const {
    for (auto it = members.rbegin(); it != members.rend(); ++it) {
        if (it->key == key) return &*it;
    }
    return nullptr;
}

const AzonValue* AzonValue::get(const std::string& key) const {
    const AzonMember* found = member(key);
    return found ? &found->value : nullptr;
}

std::optional<std::string> AzonValue::text() const { return kind == Kind::Str ? std::optional<std::string>(content) : std::nullopt; }

const AzonValue* objectAt(const AzonValue& object, const std::string& key) {
    const AzonValue* value = object.get(key);
    return value && value->isObject() ? value : nullptr;
}

std::optional<std::string> textAt(const AzonValue& object, const std::string& key) {
    const AzonValue* value = object.get(key);
    return value ? value->text() : std::nullopt;
}

namespace {

bool isOneOf(char16_t c, const char* set) { return c < 0x80 && c != 0 && std::char_traits<char>::find(set, std::char_traits<char>::length(set), (char)c); }

struct Reader {
    std::u16string s;
    size_t i = 0;

    explicit Reader(const std::string& source) : s(units(source)) {}

    AzonValue document() {
        skip();
        if (peek() == u'{') {
            AzonValue object = obj();
            skip();
            if (i < s.size()) fail("unexpected '" + shown(s[i]) + "' after the document");
            return object;
        }
        size_t start = i;
        AzonValue object = value(AzonValue::Kind::Obj, start);
        object.members = members(std::nullopt);
        object.end = (int32_t)i;
        return object;
    }

    static AzonValue value(AzonValue::Kind kind, size_t start, size_t end = 0) {
        AzonValue v;
        v.kind = kind;
        v.start = (int32_t)start;
        v.end = (int32_t)end;
        return v;
    }

    static std::string shown(char16_t c) { return encodeUtf8(std::u16string(1, c)); }

    [[noreturn]] void fail(const std::string& message) const {
        auto end = s.begin() + (std::ptrdiff_t)std::min(i, s.size());
        int64_t line = std::count(s.begin(), end, u'\n') + 1;
        throw AzonError{"line " + str(line) + ": " + message, (int32_t)i};
    }

    std::optional<char16_t> at(size_t index) const { return index < s.size() ? std::optional<char16_t>(s[index]) : std::nullopt; }
    std::optional<char16_t> peek() const { return at(i); }

    /** Skips whitespace, commas and comments. */
    void skip() {
        while (i < s.size()) {
            char16_t c = s[i];
            if (isWhitespace(c) || c == u',') {
                i++;
            } else if (c == u'#' || (c == u'/' && at(i + 1) == u'/')) {
                while (i < s.size() && s[i] != u'\n') i++;
            } else if (c == u'/' && at(i + 1) == u'*') {
                size_t close = s.find(u"*/", i + 2);
                if (close == std::u16string::npos) fail("unterminated comment");
                i = close + 2;
            } else {
                return;
            }
        }
    }

    std::vector<AzonMember> members(std::optional<char16_t> closing) {
        std::vector<AzonMember> out;
        while (true) {
            skip();
            std::optional<char16_t> c = peek();
            if (!c) {
                if (closing) fail("missing '" + shown(*closing) + "'");
                return out;
            }
            if (c == closing) return out;
            size_t start = i;
            std::string key = *c == u'"' ? string().content : bareword();
            if (key.empty()) fail("expected a member name, found '" + shown(*c) + "'");
            skip();
            if (peek() != u':') fail("expected ':' after '" + key + "'");
            i++;
            skip();
            out.push_back(AzonMember{key, value(), (int32_t)start});
        }
    }

    AzonValue obj() {
        AzonValue object = value(AzonValue::Kind::Obj, i);
        i++;  // {
        object.members = members(u'}');
        i++;  // }
        object.end = (int32_t)i;
        return object;
    }

    AzonValue arr() {
        AzonValue array = value(AzonValue::Kind::Arr, i);
        i++;  // [
        while (true) {
            skip();
            std::optional<char16_t> c = peek();
            if (!c) fail("missing ']'");
            if (*c == u']') {
                i++;
                array.end = (int32_t)i;
                return array;
            }
            array.elements.push_back(value());
        }
    }

    AzonValue value() {
        size_t start = i;
        std::optional<char16_t> c = peek();
        if (!c) fail("expected a value");
        if (*c == u'{') return obj();
        if (*c == u'[') return arr();
        if (*c == u'"') return string();
        if (*c == u'-' || isDigit(*c)) return number();
        std::string word = bareword();
        if (word == "true" || word == "false") {
            AzonValue truth = value(AzonValue::Kind::Bool, start, i);
            truth.truth = word == "true";
            return truth;
        }
        if (word == "null") return value(AzonValue::Kind::Null, start, i);
        if (word.empty()) fail("unexpected '" + shown(*c) + "'");
        AzonValue text = value(AzonValue::Kind::Str, start, i);
        text.content = word;
        return text;
    }

    std::string bareword() {
        size_t start = i;
        while (i < s.size() && (isLetterOrDigit(s[i]) || isOneOf(s[i], "_-."))) i++;
        return encodeUtf8(std::u16string_view(s).substr(start, i - start));
    }

    AzonValue number() {
        size_t start = i;
        if (peek() == u'-') i++;
        while (i < s.size() && (isDigit(s[i]) || isOneOf(s[i], ".eE+-_"))) i++;
        AzonValue number = value(AzonValue::Kind::Num, start, i);
        number.content = encodeUtf8(std::u16string_view(s).substr(start, i - start));
        return number;
    }

    char16_t next() {
        std::optional<char16_t> c = peek();
        if (!c) fail("unterminated string");
        i++;
        return *c;
    }

    AzonValue string() {
        size_t start = i;
        i++;  // "
        std::u16string out;
        while (true) {
            char16_t c = next();
            if (c == u'"') {
                AzonValue text = value(AzonValue::Kind::Str, start, i);
                text.content = encodeUtf8(out);
                return text;
            }
            if (c != u'\\') {
                out += c;
                continue;
            }
            char16_t e = next();
            if (e == u'n') {
                out += u'\n';
            } else if (e == u't') {
                out += u'\t';
            } else if (e == u'r') {
                out += u'\r';
            } else if (e == u'u') {
                std::string hex = encodeUtf8(std::u16string_view(s).substr(std::min(i, s.size()), 4));
                std::optional<int32_t> code = toIntOrNull(hex, 16);
                if (!code) fail("'\\u" + hex + "' is not a code unit");
                out += (char16_t)*code;
                i += 4;
            } else {
                out += e;
            }
        }
    }
};

}  // namespace

AzonValue Azon::parse(const std::string& source) { return Reader(source).document(); }

std::string Azon::quote(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            default: out += c;
        }
    }
    return out + "\"";
}

std::string Azon::key(const std::string& key) {
    std::u16string letters = units(key);
    bool plain = !letters.empty() && (isLetter(letters[0]) || letters[0] == u'_') &&
                 std::all_of(letters.begin(), letters.end(), [](char16_t c) { return isLetterOrDigit(c) || isOneOf(c, "_-."); });
    return plain ? key : quote(key);
}

}  // namespace azora
