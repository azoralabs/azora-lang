// List helpers whose behaviour and failure text are part of the output:
// first(), last(), single(), distinct(), and a scope guard.
#pragma once

#include "base/failure.h"

#include <algorithm>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace azora {

/** The first item; fails with NoSuchElement "List is empty." */
template <class T>
decltype(auto) first(const std::vector<T>& items) {
    if (items.empty()) failWith(FailureKind::NoSuchElement, "List is empty.");
    return items.front();
}

/** The last item; fails with NoSuchElement "List is empty." */
template <class T>
decltype(auto) last(const std::vector<T>& items) {
    if (items.empty()) failWith(FailureKind::NoSuchElement, "List is empty.");
    return items.back();
}

/** The only item; NoSuchElement "List is empty." or IllegalArgument "List has more than one element." */
template <class T>
const T& single(const std::vector<T>& items) {
    if (items.empty()) failWith(FailureKind::NoSuchElement, "List is empty.");
    if (items.size() > 1) failWith(FailureKind::IllegalArgument, "List has more than one element.");
    return items.front();
}

/** Item [i]; fails with IndexOutOfBounds "Index i out of bounds for length n". */
template <class T>
const T& at(const std::vector<T>& items, int64_t index) {
    if (index < 0 || index >= (int64_t)items.size()) {
        failWith(FailureKind::IndexOutOfBounds,
                 "Index " + std::to_string(index) + " out of bounds for length " + std::to_string(items.size()));
    }
    return items[(size_t)index];
}

/** The distinct strings, first occurrence wins, order kept. */
inline std::vector<std::string> distinct(const std::vector<std::string>& items) {
    std::vector<std::string> out;
    std::unordered_set<std::string> seen;
    for (const std::string& item : items) {
        if (seen.insert(item).second) out.push_back(item);
    }
    return out;
}

/** True when [item] is in [items]. */
inline bool contains(const std::vector<std::string>& items, const std::string& item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

/** [a] followed by [b]. */
template <class T>
std::vector<T> concat(std::vector<T> a, const std::vector<T>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

/** Runs [action] however the scope ends. */
struct Finally {
    std::function<void()> action;
    ~Finally() { action(); }
};

}  // namespace azora
