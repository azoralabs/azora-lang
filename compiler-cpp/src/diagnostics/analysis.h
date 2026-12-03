// Analysis for tooling: immutable source snapshots in, diagnostics and
// semantic facts out, without running a backend.
#pragma once

#include "base/ordered.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/source_model.h"
#include "frontend/ast.h"
#include "semantic/semantic_facts.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace azora {

struct StdlibInjector;

enum class AnalysisMode : uint8_t { BUILD, IDE };
enum class AnalysisDepth : uint8_t { SYNTAX, SYMBOLS, TYPES, FULL_SEMANTIC, IR, BACKEND };
/** How much of the snapshot analysis proved: all of it, all after recovering, part of it, or nothing past a blocking error. */
enum class AnalysisCompleteness : uint8_t { COMPLETE, RECOVERED, PARTIAL, BLOCKED };

/** The completeness's lower-case name, as the analysis protocol writes it. */
inline const char* completenessName(AnalysisCompleteness completeness) {
    switch (completeness) {
        case AnalysisCompleteness::COMPLETE: return "complete";
        case AnalysisCompleteness::RECOVERED: return "recovered";
        case AnalysisCompleteness::PARTIAL: return "partial";
        case AnalysisCompleteness::BLOCKED: return "blocked";
    }
    return "blocked";
}

struct DiagnosticPolicy {
    bool warningsAsErrors = false;
    int32_t maximumDiagnostics = 200;
    /**
     * Also warn where the unit's own code uses an `@Experimental` declaration.
     * Off unless asked for: most of std is experimental in 0.1 (STABILITY_DIP §3).
     */
    bool reportExperimental = false;
};

/** Thrown when an analysis request is cancelled between roots. */
struct AnalysisCancelled {
    const char* message = "analysis cancelled";
};

struct AnalysisRequest {
    std::vector<SourceUnit> sources;
    /** The sources analyzed as programs; every source when empty. The others are their libraries. */
    std::vector<std::string> roots;
    AnalysisMode mode = AnalysisMode::IDE;
    AnalysisDepth depth = AnalysisDepth::FULL_SEMANTIC;
    std::optional<std::string> target;
    OrderedMap<std::string, std::string> defines;
    DiagnosticPolicy policy;
    /** Asked between roots; true stops the analysis. */
    std::function<bool()> isCancelled = [] { return false; };
};

/**
 * What one analysis found. The program lives in the arena the analysis was
 * given, which must outlive the snapshot, and its library declarations in the
 * injector's, which the snapshot keeps.
 */
struct AnalysisSnapshot {
    std::string id;
    /** The request's sources by id. */
    OrderedMap<std::string, SourceUnit> sources;
    std::optional<Program> program;
    std::shared_ptr<StdlibInjector> libraries;
    std::vector<AzoraDiagnostic> diagnostics;
    AnalysisCompleteness completeness = AnalysisCompleteness::COMPLETE;
    SemanticFacts semanticFacts;
};

}  // namespace azora
