// Compiler diagnostics: what went wrong, where, and the edits that fix it.
//
// An AzoraDiagnostic carries what every diagnostic has - a stable code, the
// stage that found it, a severity, the span it is about, related locations,
// suggestions and machine-applicable fixes - and, in `detail`, what its kind
// adds. Tooling reads these; it never parses a rendered message.
#pragma once

#include "diagnostics/source_model.h"
#include "frontend/token.h"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace azora {

enum class DiagnosticStage : uint8_t {
    CONFIGURATION, MODULE_LOADING, LEXER, PARSER, MACRO_EXPANSION, AST_VALIDATION,
    SYMBOLS, TYPES, SEMANTIC, EFFECTS, OWNERSHIP, BORROWING, CTCE, IR, BACKEND, COMPILER,
};

enum class DiagnosticSeverity : uint8_t { ERROR, WARNING, INFORMATION, HINT };
enum class DiagnosticTag : uint8_t { UNNECESSARY, DEPRECATED, UNSAFE, EXPERIMENTAL, GENERATED };
enum class FixKind : uint8_t { QUICK_FIX, REFACTOR_REWRITE, SOURCE_FIX_ALL };
enum class FixApplicability : uint8_t { MACHINE_APPLICABLE, MAYBE_INCORRECT, HAS_PLACEHOLDERS, UNSPECIFIED };

/** The severity's lower-case name, as the analysis protocol writes it. */
const char* severityName(DiagnosticSeverity severity);

struct LabeledSpan {
    SourceSpan span;
    std::optional<std::string> label;
};

struct RelatedLocation {
    SourceSpan span;
    std::string message;
};

struct DiagnosticNote {
    std::string message;
};

struct DiagnosticSuggestion {
    std::string message;
};

/** Replaces [range] of [source] with [replacement], if the text there is still [expectedText] in [requiredVersion]. */
struct SourceEdit {
    std::string source;
    SourceSpan range;
    std::string replacement;
    std::optional<std::string> expectedText;
    std::optional<int64_t> requiredVersion;
};

struct DiagnosticFix {
    std::string id;
    std::string title;
    FixKind kind = FixKind::QUICK_FIX;
    FixApplicability applicability = FixApplicability::UNSPECIFIED;
    bool preferred = false;
    std::vector<SourceEdit> edits;
    std::optional<std::string> resolver;
};

enum class SymbolNamespace : uint8_t {
    VALUE,
    TYPE,
    FUNCTION,
    MODULE,
    MEMBER,
    /** A conformance name accepted by `derives` and `impl … for …`. */
    SPEC_OR_DECORATOR,
};

struct SymbolCandidate {
    std::string name;
    std::optional<SourceSpan> declaration;
};

// -- What each kind of diagnostic adds ------------------------------------------------

struct UnexpectedCharacter {
    std::string character;
};

struct UnexpectedToken {
    TokenType found = TokenType::EOF_;
    std::vector<std::string> expected;
    std::string context;
};

struct MissingToken {
    std::string expected;
};

struct UndefinedSymbol {
    std::string symbol;
    SymbolNamespace namespace_ = SymbolNamespace::VALUE;
    std::optional<std::string> providerModule;
    std::vector<SymbolCandidate> candidates;
};

struct TypeMismatch {
    std::string expected;
    std::string actual;
};

struct UnusedDeclaration {
    std::string name;
    std::string declarationKind;
};

/**
 * A variant owner repeated where the surrounding expression already fixes the
 * value's type: `kind == FileKind.File` can be written `kind == .File`.
 *
 * This is semantic rather than textual: it is reported only once the compiler
 * has proved that [qualifier] names the same enum or slot as the expected type
 * and that [variant] is one of its cases.
 */
struct RedundantVariantQualifier {
    std::string qualifier;
    std::string variant;
};

struct UseAfterTake {
    std::string place;
    SourceSpan takenAt;
};

struct InternalCompilerFailure {
    std::string crashId;
    std::string phase;
};

/** A message from a pass that does not report a structured kind of its own. */
struct LegacyUnstructuredDiagnostic {
    std::string message;
};

struct AzoraDiagnostic {
    std::string code;
    DiagnosticStage stage = DiagnosticStage::COMPILER;
    DiagnosticSeverity severity = DiagnosticSeverity::ERROR;
    LabeledSpan primary;
    std::vector<RelatedLocation> related;
    std::vector<DiagnosticNote> notes;
    std::vector<DiagnosticSuggestion> suggestions;
    std::vector<DiagnosticFix> fixes;
    std::vector<DiagnosticTag> tags;
    std::optional<std::string> suppression;
    std::variant<UnexpectedCharacter, UnexpectedToken, MissingToken, UndefinedSymbol, TypeMismatch, UnusedDeclaration,
                 RedundantVariantQualifier, UseAfterTake, InternalCompilerFailure, LegacyUnstructuredDiagnostic>
        detail;
};

/** Each kind of diagnostic with its code, stage, severity, tags and suppression key. */
namespace Diagnostics {
AzoraDiagnostic unexpectedCharacter(std::string character, LabeledSpan primary);
AzoraDiagnostic unexpectedToken(UnexpectedToken detail, LabeledSpan primary, std::vector<DiagnosticFix> fixes = {});
AzoraDiagnostic missingToken(std::string expected, LabeledSpan primary, std::vector<DiagnosticFix> fixes);
AzoraDiagnostic undefinedSymbol(UndefinedSymbol detail, LabeledSpan primary, std::vector<DiagnosticFix> fixes = {});
AzoraDiagnostic typeMismatch(std::string expected, std::string actual, LabeledSpan primary);
AzoraDiagnostic unusedDeclaration(std::string name, std::string declarationKind, LabeledSpan primary,
                                  std::vector<DiagnosticFix> fixes = {});
AzoraDiagnostic redundantVariantQualifier(std::string qualifier, std::string variant, LabeledSpan primary,
                                          std::vector<DiagnosticFix> fixes);
AzoraDiagnostic useAfterTake(std::string place, LabeledSpan primary, SourceSpan takenAt,
                             std::vector<DiagnosticSuggestion> suggestions = {});
AzoraDiagnostic internalCompilerFailure(std::string crashId, std::string phase, LabeledSpan primary);
AzoraDiagnostic legacyUnstructured(std::string message, DiagnosticStage stage, DiagnosticSeverity severity, LabeledSpan primary,
                                   std::string code = "AZ-CMP-9000", std::vector<DiagnosticFix> fixes = {},
                                   std::optional<std::string> suppression = std::nullopt);
}  // namespace Diagnostics

/** The one-line message a diagnostic is shown with. */
namespace DiagnosticRenderer {
std::string summary(const AzoraDiagnostic& diagnostic);
std::string summary(const UndefinedSymbol& diagnostic);
}  // namespace DiagnosticRenderer

struct DiagnosticDescriptor {
    std::string code;
    std::string title;
    DiagnosticSeverity defaultSeverity = DiagnosticSeverity::ERROR;
    std::optional<std::string> suppression;
    std::optional<std::string> documentationPath;
};

/** Every diagnostic code the compiler reports, each once. */
namespace DiagnosticRegistry {
const std::vector<DiagnosticDescriptor>& descriptors();
}

}  // namespace azora
