// Where an `import` goes, as one source edit.
//
// Compiler fixes and editor completion share this placement. It works on the
// source text rather than an editor model, so every client receives the same
// edit. Offsets count UTF-16 units.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace azora {

/** Replaces [start, endExclusive) with [replacement]: adds one import without touching unrelated text. */
struct PlannedImportEdit {
    int32_t start = 0;
    int32_t endExclusive = 0;
    std::string replacement;
};

namespace ImportEditPlanner {
/**
 * The edit that makes [symbol] of [module] (or the module itself) nameable in
 * [source], or none when an import already reaches it. A symbol joins an
 * existing selection of the module; otherwise a new line goes in sorted place
 * among sorted imports, after the last import, or after the module header.
 */
std::optional<PlannedImportEdit> plan(const std::string& source, const std::string& module,
                                      const std::optional<std::string>& symbol = std::nullopt);
}  // namespace ImportEditPlanner

}  // namespace azora
