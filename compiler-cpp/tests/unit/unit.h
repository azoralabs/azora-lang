// The unit tests' harness: a test is a function that registers itself, and an
// expectation that fails names its line and both values and lets the rest run.
#pragma once

#include "base/failure.h"
#include "base/text.h"

#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace azora::unit {

bool add(const char* file, const char* name, void (*body)());

/** Notes a failed expectation of the running test. */
void failed(const char* file, int line, const std::string& what);

inline std::string shown(const std::string& value) { return "\"" + value + "\""; }
inline std::string shown(const char* value) { return shown(std::string(value)); }
inline std::string shown(bool value) { return value ? "true" : "false"; }
template <typename T>
std::string shown(const T& value) {
    std::ostringstream out;
    out << value;
    return out.str();
}
template <typename T>
std::string shown(const std::optional<T>& value) {
    return value ? shown(*value) : "none";
}
template <typename T>
std::string shown(const std::vector<T>& values) {
    std::string out = "[";
    for (const T& value : values) out += (out.size() > 1 ? ", " : "") + shown(value);
    return out + "]";
}

template <typename A, typename B>
void expectEqual(const char* file, int line, const A& expected, const B& actual) {
    if (!(expected == actual)) failed(file, line, "expected " + shown(expected) + "\n      actual " + shown(actual));
}

/** The message [body] fails the compilation with, or none when it does not. */
template <typename Body>
std::optional<std::string> failureOf(Body body) {
    try {
        body();
    } catch (const CompileFailure& failure) {
        return failure.message;
    }
    return std::nullopt;
}

}  // namespace azora::unit

#define TEST(name)                                                                             \
    static void name();                                                                        \
    [[maybe_unused]] static const bool name##Added = azora::unit::add(__FILE__, #name, name); \
    static void name()

#define EXPECT(condition) \
    ((condition) ? (void)0 : azora::unit::failed(__FILE__, __LINE__, "not true: " #condition))
#define EXPECT_EQ(expected, actual) azora::unit::expectEqual(__FILE__, __LINE__, expected, actual)
/** [text] holds [part]; a failure shows the whole text. */
#define EXPECT_IN(part, text)                                                                                                         \
    (azora::contains(std::string_view(text), std::string_view(part)) ? (void)0                                                        \
                                                                     : azora::unit::failed(__FILE__, __LINE__, "no " +                \
                                                                                                                   azora::unit::shown(part) + \
                                                                                                                   " in\n" + std::string(text)))
/** [text] does not hold [part]. */
#define EXPECT_NOT_IN(part, text) \
    (!azora::contains(std::string_view(text), std::string_view(part)) ? (void)0 : azora::unit::failed(__FILE__, __LINE__, "unexpected " + azora::unit::shown(part) + " in\n" + std::string(text)))
