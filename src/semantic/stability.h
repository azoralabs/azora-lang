// Reporting uses of `@Deprecated` and `@Experimental` declarations
// (STABILITY_DIP §3-§4).
//
// A use is found in one of two ways, because a use is written in one of two
// ways:
//
//  - By name - a call, a construction, a type, a global, a qualified variant,
//    a decorator. The name says which declaration it is, so these are read
//    from the program as written (WrittenUses), before compile-time evaluation
//    can fold a call away.
//  - Through a value - `list.add(x)`, `point.x`, `.Red` where a `Color` is
//    expected. Only type resolution knows the receiver's type, so the resolver
//    reports what each member resolved to (StabilityRecorder).
//
// Only the compiled unit's own code is checked: a library's uses of its own
// declarations are the library's business, reported when it is compiled.
#pragma once

#include "base/ordered.h"
#include "frontend/ast.h"

#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace azora {

/** What a stability decorator says. */
enum class StabilityKind : uint8_t { DEPRECATED, EXPERIMENTAL };

/** One `@Deprecated` or `@Experimental` on a declaration. */
struct StabilityMark {
    StabilityKind kind = StabilityKind::DEPRECATED;
    std::optional<std::string> since;
    /** `@Deprecated(replacement: …)` - what to write instead. */
    std::optional<std::string> replacement;
};

/** Reads the stability decorators out of a declaration's annotations. */
namespace StabilityMarks {
inline const char* const DEPRECATED = "Deprecated";
inline const char* const EXPERIMENTAL = "Experimental";
inline const char* const STABLE = "Stable";
inline const char* const SINCE = "Since";

std::vector<StabilityMark> of(const std::vector<Annotation>& annotations);
/** Whether [annotations] declare [kind] themselves. */
bool declares(const std::vector<Annotation>& annotations, StabilityKind kind);
/** Whether [annotations] answer for a use of [kind] inside them: `@Supress(kind: .Deprecated)` / `.Experimental`. */
bool suppresses(const std::vector<Annotation>& annotations, StabilityKind kind);
const char* suppressionCase(StabilityKind kind);
/**
 * The marks a member carries: its own, and those of the `impl` block it was
 * written in. A member's own `@Stable` or `@Since` says it is not experimental
 * even where its block is; nothing un-deprecates a member of a deprecated block.
 */
std::vector<StabilityMark> ofMember(const std::vector<Annotation>& member, const std::vector<Annotation>& block);
}  // namespace StabilityMarks

/**
 * The declarations a stability decorator can mark, each by the key a use names it by:
 * `fn:<name>`, `member:<symbol>`, `spec:<Spec>.<member>`, `type:<name>`,
 * `variant:<Type>.<case>`, `field:<Pack>.<field>`, `value:<name>`.
 */
struct StabilityIndex {
    OrderedMap<std::string, std::vector<StabilityMark>> marks;

    /** The marks of [key], none when it is unmarked. */
    std::vector<StabilityMark> get(const std::string& key) const;
    bool isMarked(const std::string& key) const { return marks.contains(key); }
    /** This index over [other]: a key both mark takes this index's marks. */
    StabilityIndex plus(const StabilityIndex& other) const;

    static StabilityIndex of(const Program& program);
};

/**
 * Which declarations the compiled unit wrote itself, read from it as parsed -
 * before libraries are added or members generated. Generated code is not
 * reported: the author did not write the use.
 */
struct UserCode {
    std::optional<std::string> moduleName;
    std::unordered_set<std::string> functions;
    std::unordered_set<std::string> values;
    std::unordered_set<std::string> types;
    /** A member written in one of the unit's own `impl` blocks: `name|line|column`. */
    std::unordered_set<std::string> members;
    /** The decorators above the unit's `module` header. */
    std::vector<Annotation> moduleAnnotations;

    /** Whether the unit is part of the standard library, whose own experimental uses are not reported. */
    bool isStandardLibrary() const;
    bool isFunction(const std::string& name) const { return functions.count(name) != 0; }
    bool isValue(const std::string& name) const { return values.count(name) != 0; }
    bool isType(const std::string& name) const { return types.count(name) != 0; }
    bool isImpl(const TopLevelImpl& impl) const { return !impl.declaringModule || impl.declaringModule == moduleName; }
    bool isMember(const TopLevelImpl& impl, const FuncDecl& method) const;
    /** Whether [item] - a declaration of the program as later passes see it - was written by the unit. */
    bool owns(const TopLevel& item) const;

    static UserCode of(const Program& parsed);
};

/**
 * One use of a declaration that may carry a stability mark. [context] is the
 * decorators of the declarations the use is written inside, innermost first.
 */
struct StabilityUse {
    std::string key;
    std::string shown;
    int32_t line = 0;
    int32_t column = 0;
    std::vector<Annotation> context;
};

/**
 * Collects the uses the resolver makes through a value while it checks the
 * unit's own code. The resolver says where it is (enter…/leave) and what each
 * member resolved to; this decides whether that is the unit's own code.
 */
struct StabilityRecorder {
    explicit StabilityRecorder(const UserCode* user = nullptr) : user(user) {}

    /** Where the resolver is: the decorators in force, or none outside the unit's own code. */
    using Owner = std::optional<std::vector<Annotation>>;

    const UserCode* user = nullptr;
    Owner owner;
    std::unordered_map<std::string, std::vector<Annotation>> typeAnnotations;
    std::vector<StabilityUse> uses;

    /** Called once per resolution, with the program it resolves. */
    void attach(const Program& program);
    void leave(Owner previous) { owner = std::move(previous); }
    Owner enterFunction(const FuncDecl& func);
    Owner enterMethod(const TopLevelImpl& impl, const FuncDecl& method);
    Owner enterTest(const TopLevelTest& test);
    Owner enterValue(const std::string& name, const std::vector<Annotation>& annotations);
    /** A pack's or decorator's field defaults. */
    Owner enterType(const std::string& name, const std::vector<Annotation>& annotations);

    /** A member of a value, resolved to the method-table [symbol] declared on [type]. */
    void member(const std::string& symbol, const std::string& type, const std::string& name, int32_t line, int32_t column);
    /** A stored field of a value. */
    void field(const std::string& type, const std::string& name, int32_t line, int32_t column);
    /** A member reached through a spec-typed value. */
    void specMember(const std::string& spec, const std::string& name, int32_t line, int32_t column);
    /** `.Case` or `.member(…)` where the position states the type: a case, or a member lifted to the type. */
    void inferred(const std::string& type, const std::string& name, int32_t line, int32_t column);
    /** A construction that resolved to a declared `ctor`, by its factory. */
    void constructor(const std::string& factory, const std::string& type, int32_t line, int32_t column);

    Owner enter(Owner next);
    void note(const std::string& key, const std::string& shown, int32_t line, int32_t column);
};

/**
 * The uses written by name in the unit's own code: calls, constructions,
 * types, globals, qualified cases and decorators. A name a local binding
 * shadows is not the declaration it shadows.
 */
namespace WrittenUses {
std::vector<StabilityUse> collect(const Program& program, const UserCode& user, const StabilityIndex& index);
}

/**
 * Turns the uses found into warnings. A deprecated declaration's use is always
 * a warning; an experimental one's only when asked for ([reportExperimental]),
 * and never inside the standard library itself (STABILITY_DIP §3).
 */
namespace StabilityReport {
std::vector<std::string> warnings(const std::vector<StabilityUse>& uses, const StabilityIndex& index, const UserCode& user,
                                  bool reportExperimental);
}

}  // namespace azora
