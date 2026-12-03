// AZON - Azora Object Notation - as the package manager reads and edits it.
//
// A document is an implicit object: `key: value` members separated by newlines,
// with no surrounding braces. Values are strings, numbers, objects `{ … }`,
// arrays `[ … ]` and the barewords `true`, `false` and `null`. Commas may
// separate members and elements, and `//`, `#` and `/* */` comments may stand
// wherever whitespace may, so a JSON document is also AZON.
//
// Every value keeps the span of source it was read from, in UTF-16 units, so a
// manifest can be edited in place - `azora add` inserts one member, `azora
// remove` deletes one - without rewriting the comments and layout around it.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace azora {

struct AzonMember;

struct AzonValue {
    enum class Kind : uint8_t { Obj, Arr, Str, Num, Bool, Null };
    Kind kind = Kind::Null;
    int32_t start = 0;
    int32_t end = 0;
    /** Obj. */
    std::vector<AzonMember> members;
    /** Arr. */
    std::vector<AzonValue> elements;
    /** Str: its value; Num: as written. */
    std::string content;
    /** Bool. */
    bool truth = false;

    bool isObject() const { return kind == Kind::Obj; }
    /** An object's member named [key] (the last one, when it is written twice), or null. */
    const AzonMember* member(const std::string& key) const;
    /** The value of an object's member named [key], or null. */
    const AzonValue* get(const std::string& key) const;
    /** The text of a string value, or none for anything else. */
    std::optional<std::string> text() const;
};

/** `key: value`, spanning from the key to the end of the value. */
struct AzonMember {
    std::string key;
    AzonValue value;
    int32_t start = 0;
};

/** A document that is not AZON; [offset] is where reading stopped. */
struct AzonError {
    std::string message;
    int32_t offset = 0;
};

namespace Azon {
/** Reads [source]: an explicit `{ … }` document, or an implicit top-level object. Throws AzonError. */
AzonValue parse(const std::string& source);

/** [text] as an AZON string literal. */
std::string quote(const std::string& text);

/** [key] as written in a member: bare when it is a plain name, else quoted. */
std::string key(const std::string& key);
}  // namespace Azon

/** The value of member [key] of [object] when it is an object, or null. */
const AzonValue* objectAt(const AzonValue& object, const std::string& key);
/** The text of member [key] of [object], or none when it is missing or no string. */
std::optional<std::string> textAt(const AzonValue& object, const std::string& key);

}  // namespace azora
