// Port of semantic/SemanticPipeline.kt (in part; see semantic_pipeline.h).
#include "semantic/semantic_pipeline.h"

#include "base/numbers.h"
#include "base/text.h"
#include "semantic/ctfe_evaluator.h"
#include "semantic/impl_parameter_aligner.h"
#include "semantic/signature_access_checker.h"
#include "semantic/symbol_collector.h"

namespace azora {
namespace SemanticPipeline {

namespace {

bool hasHardErrors(const std::vector<std::string>& errors) {
    for (const std::string& e : errors) {
        if (!startsWith(e, "warning:")) return true;
    }
    return false;
}

}  // namespace

SemanticResult analyze(Arena& arena, const Program& program, const OrderedMap<std::string, std::string>& defines, Stop stopAfter) {
    SemanticResult result;
    result.table = std::make_shared<SymbolTable>();
    SymbolTable& table = *result.table;
    std::vector<std::string>& allErrors = result.errors;

    // CLI `-D NAME=VAL` overrides, as compile-time literals merged into the top-level constants.
    OrderedMap<std::string, Expr> defineExprs;
    for (const auto& [name, raw] : defines) {
        std::string v = trim(raw);
        Expr value;
        if (v == "true") {
            value = make(arena, ExprBoolLiteral{true, 0, 0});
        } else if (v == "false") {
            value = make(arena, ExprBoolLiteral{false, 0, 0});
        } else if (std::optional<int32_t> i = toIntOrNull(v, 10)) {
            value = make(arena, ExprIntLiteral{(int64_t)*i, 0, 0});
        } else {
            value = make(arena, ExprStringLiteral{v, 0, 0});
        }
        defineExprs.set(name, value);
    }

    // Pass 0: an implementation's target declares parameters; a type written there is refused.
    std::vector<std::string> targetErrors = ImplParameterAligner::typesWrittenAsParameters(program);
    if (!targetErrors.empty()) {
        allErrors.insert(allErrors.end(), targetErrors.begin(), targetErrors.end());
        result.program = program;
        return result;
    }
    // An implementation written with its own parameter names is typed by its pack's.
    Program currentProgram = ImplParameterAligner::align(arena, program);
    CtfeEvaluator topLevelCtfe(arena, table);
    CtfeEvaluator::CtfeResult topResult = topLevelCtfe.evaluateTopLevel(currentProgram);
    allErrors.insert(allErrors.end(), topResult.errors.begin(), topResult.errors.end());
    if (hasHardErrors(topResult.errors)) {
        result.program = currentProgram;
        return result;
    }
    currentProgram = topResult.program;
    result.program = currentProgram;
    if (stopAfter == Stop::TopLevel) return result;

    // Pass 1: symbol collection - every declaration registered, so forward references work.
    std::vector<std::string> collectErrors = SymbolCollector::collect(arena, currentProgram, table);
    allErrors.insert(allErrors.end(), collectErrors.begin(), collectErrors.end());
    result.collected = true;
    if (!collectErrors.empty() || stopAfter == Stop::Collect) return result;

    // Top-level compile-time constants were folded out before collection; keep them visible in bodies.
    OrderedMap<std::string, Expr> topLevelConstants = topLevelCtfe.topLevelConstants;
    for (const auto& [name, value] : defineExprs) topLevelConstants.set(name, value);

    // Pass 2: a `@SignatureOnly` function may not be reached from a `@DeclaresAccess` body.
    std::vector<std::string> accessErrors = SignatureAccessChecker::check(currentProgram);
    allErrors.insert(allErrors.end(), accessErrors.begin(), accessErrors.end());
    if (!accessErrors.empty()) return result;

    // Pass 3: the CTCE fixed-point loop - fold until the AST stops changing.
    int32_t iteration = 0;
    while (iteration < MAX_CTFE_ITERATIONS) {
        iteration++;
        CtfeEvaluator ctfe(arena, table);
        ctfe.seedConstants = topLevelConstants;
        ctfe.seedConstantTypes = topLevelCtfe.topLevelConstantTypes;
        CtfeEvaluator::CtfeResult ctfeResult = ctfe.evaluate(currentProgram);
        allErrors.insert(allErrors.end(), ctfeResult.errors.begin(), ctfeResult.errors.end());
        if (hasHardErrors(ctfeResult.errors)) return result;
        currentProgram = ctfeResult.program;
        result.program = currentProgram;
        if (!ctfeResult.changed) break;
    }
    result.ctfeIterations = iteration;
    if (stopAfter == Stop::Ctfe) return result;
    return result;
}

}  // namespace SemanticPipeline
}  // namespace azora
