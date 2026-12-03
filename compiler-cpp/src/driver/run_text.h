// What a run, an analysis or a failure looks like as text: the form the test
// cases and the differential checks compare.
#pragma once

#include "base/failure.h"
#include "diagnostics/analysis.h"
#include "ir/ir.h"

#include <string>
#include <vector>

namespace azora {

/** `(Failure <kind> "message")`. */
std::string failureText(const CompileFailure& failure);

/**
 * What interpreting [ir] with [arguments] wrote, then how the run ended; then,
 * for a program with tests, each test's result. Every run has a process of its
 * own and a time limit, past which it is reported as a timeout.
 */
std::string interpretRun(const IrProgram& ir, const std::vector<std::string>& arguments = {});

/** One analysis, as far as tooling can see it. */
namespace AnalysisText {
/** The protocol line: the snapshot and its diagnostics. */
std::string protocol(const AnalysisSnapshot& snapshot);
/** The hover, definition and completions at each identifier of [unit] where any is known. */
std::string queries(const AnalysisSnapshot& snapshot, const SourceUnit& unit);
/** Every fact, in the order recorded. */
std::string facts(const AnalysisSnapshot& snapshot);
}  // namespace AnalysisText

}  // namespace azora
