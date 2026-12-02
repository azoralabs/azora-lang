// The analysis protocol (version 1): an analysis snapshot as the one JSON
// line editors read. Spans carry UTF-16 offsets and zero-based line and UTF-8
// byte positions.
#pragma once

#include "diagnostics/analysis.h"

#include <string>
#include <unordered_map>

namespace azora {

/** Renders one snapshot's diagnostics and query results. */
struct AnalysisProtocol {
    explicit AnalysisProtocol(const AnalysisSnapshot& snapshot) : snapshot(snapshot) {}

    /** [value] as a JSON string. */
    static std::string json(const std::string& value);

    /** `{"source":…,"start":…,…}`. */
    std::string range(const SourceSpan& span);
    /** The snapshot's diagnostics, comma-separated. */
    std::string diagnostics();
    /** The hover at [offset] of [source], or `null`. */
    std::string hover(const std::string& source, int32_t offset);
    /** The definition of what is at [offset], or `null`. */
    std::string definition(const std::string& source, int32_t offset);
    /** The completions at [offset] starting with [prefix], as an array. */
    std::string complete(const std::string& source, int32_t offset, const std::string& prefix);
    /** The whole line: the snapshot, then [queryFields] (`,"query":…,"result":…`, or nothing). */
    std::string line(int64_t version, const std::string& queryFields);

    const AnalysisSnapshot& snapshot;

private:
    std::string located(const SourceSpan& span);
    const StringLineIndex* index(const std::string& source);

    std::unordered_map<std::string, StringLineIndex> indexes;
};

}  // namespace azora
