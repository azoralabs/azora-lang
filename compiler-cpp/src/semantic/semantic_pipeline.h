// Port of semantic/SemanticPipeline.kt - growing pass by pass through stage 5.
// analyze() runs the passes in Kotlin's order and returns where Kotlin does;
// [stopAfter] ends it at one of stage 5's compare points (CPP_PORT_PLAN.md §9).
#pragma once

#include "base/ordered.h"
#include "frontend/ast.h"
#include "semantic/symbol_table.h"

#include <memory>
#include <string>
#include <vector>

namespace azora {

enum class SemanticSymbolNamespace : uint8_t { FUNCTION, VALUE };

/** Exact source occurrence retained by semantic name resolution for tooling. */
struct SemanticUnresolvedSymbol {
    std::string internalName;
    std::string sourceName;
    SemanticSymbolNamespace namespace_ = SemanticSymbolNamespace::FUNCTION;
    int32_t line = 0;
    int32_t column = 0;
    int32_t length = 0;
    std::string renderedMessage;
    /** How the program could have named what was meant (`Const::five`). */
    std::vector<std::string> scopeAlternatives;
};

/** A compiler-proven `Type.Case` occurrence whose expected type permits `.Case`. */
struct SemanticRedundantVariantQualifier {
    std::string qualifier;
    std::string variant;
    int32_t line = 0;
    int32_t column = 0;
    /** Source length of `Type.`. */
    int32_t length = 0;
};

struct SemanticResult {
    Program program;
    std::shared_ptr<SymbolTable> table;
    std::vector<std::string> errors;
    /** Whether SymbolCollector ran (the table holds the program's declarations). */
    bool collected = false;
    /** How many CTCE iterations ran (Kotlin's `iteration`, read after type resolution). */
    int32_t ctfeIterations = 0;
};

namespace SemanticPipeline {

/** Stage 5's compare points, in pipeline order. */
enum class Stop : uint8_t {
    /** After ImplParameterAligner and the top-level CtfeEvaluator pass (5.1). */
    TopLevel,
    /** After SymbolCollector (5.2). */
    Collect,
    /** After SignatureAccessChecker and the CTCE fixed-point loop (5.3, 5.4). */
    Ctfe,
};

/** Kotlin SemanticPipeline's maxCtfeIterations default. */
inline constexpr int32_t MAX_CTFE_ITERATIONS = 100;

SemanticResult analyze(Arena& arena, const Program& program, const OrderedMap<std::string, std::string>& defines, Stop stopAfter);

}  // namespace SemanticPipeline
}  // namespace azora
