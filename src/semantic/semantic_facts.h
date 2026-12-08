// What type resolution proved about the written program, for editors:
// hover, go-to-definition and completion.
//
// Type resolution reports what each expression resolved to and which
// declaration each name bound (SemanticFactRecorder). SemanticFacts turns that
// into source-qualified facts, locating each declaration and use in the text
// as written. These come from resolution, never from guessing what a name
// means: the written tokens only locate what was already resolved.
#pragma once

#include "base/ordered.h"
#include "diagnostics/source_model.h"
#include "frontend/ast.h"
#include "ir/ir_type.h"

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace azora {

struct VariableSymbol;
struct FunctionSymbol;
struct SymbolTable;

/** The function or method whose body the resolver is in: its name and the line it is declared on. */
struct SemanticOwner {
    std::string name;
    int32_t line = 0;
};

struct ResolvedVariableDeclaration {
    SemanticOwner owner;
    std::string id;
    std::string name;
    IrType type;
    int32_t line = 0;
    int32_t column = 0;
    int32_t length = 0;
};

struct ResolvedVisibleVariable {
    std::string id;
    std::string name;
    IrType type;
};

/** One resolved expression: where it is, what it named, its type, its receiver's type and the variables in scope there. */
struct ResolvedOccurrence {
    SemanticOwner owner;
    int32_t line = 0;
    int32_t column = 0;
    int32_t length = 0;
    std::optional<std::string> name;
    IrType type;
    std::optional<std::string> symbol;
    IrType receiver;
    /** Each visible spelling and the variable it names, innermost binding winning. */
    std::vector<std::pair<std::string, ResolvedVisibleVariable>> visible;
};

/**
 * Collects what type resolution resolved, while [enabled]: analysis for tooling turns it on, a compile never does.
 * Folds are kept either way, so a diagnostic can name the call that was written.
 */
struct SemanticFactRecorder {
    bool enabled = false;
    std::optional<SemanticOwner> owner;
    std::vector<ResolvedVariableDeclaration> declarations;
    std::vector<ResolvedOccurrence> occurrences;

    /**
     * An expression compile-time evaluation put in place of [original].
     *
     * `fin result = plus(2, 3)` reaches type resolution as `5`: the call the
     * author wrote is gone, and with it hover and go-to-definition on `plus`.
     * Evaluation records the replacement here, and resolution records the
     * original call when it resolves the replacement. Recorded before
     * resolution starts, so reset keeps them.
     */
    void folded(const Expr& replacement, const ExprCall& original);
    /** The call [expr] replaced at compile time, or null. */
    const ExprCall* foldedCall(const Expr& expr) const;

    /** Forgets everything but the folds: resolution is about to run again. */
    void reset();

    /** Enters the body of [name] declared on [line]; returns the owner to restore. */
    std::optional<SemanticOwner> enterOwner(const std::string& name, int32_t line);
    void leaveOwner(std::optional<SemanticOwner> previous) { owner = std::move(previous); }

    void declaration(const VariableSymbol& symbol, int32_t line, int32_t column = 0, int32_t length = 0);
    void reference(const Expr& expr, const VariableSymbol& symbol);
    void reference(const Expr& expr, const FunctionSymbol& symbol);
    /** [expr] calls [symbol]; with [receiverType], the call's receiver has that type. */
    void callable(const Expr& expr, const FunctionSymbol& symbol, const IrType& receiverType = IrType{});
    void expression(const Expr& expr, const IrType& type, const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible);
    void checkpoint(int32_t line, int32_t column, const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible);

    /** `local:N`: each variable is numbered when first recorded. */
    std::string id(const VariableSymbol& symbol);
    std::vector<std::pair<std::string, ResolvedVisibleVariable>> visibleOf(
        const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible);

    std::unordered_map<const VariableSymbol*, int32_t> variableIds;
    /** The last type recorded for each expression node. */
    std::unordered_map<const void*, IrType> expressions;
    /** The last symbol recorded for each expression node. */
    std::unordered_map<const void*, std::string> references;
    /** Each folded replacement's node and the call it replaced; the last fold of a node wins. */
    std::unordered_map<const void*, const ExprCall*> folds;
};

struct SemanticSymbol {
    std::string id;
    std::string name;
    /** `function`, `variable` or `field`. */
    std::string kind;
    std::string type;
    std::optional<SourceSpan> declaration;
};

struct SemanticOccurrence {
    SourceSpan span;
    std::optional<std::string> type;
    std::optional<std::string> symbol;
    /** The ids of the variables in scope. */
    std::vector<std::string> visible;
    /** The ids of the receiver's public fields and methods. */
    std::vector<std::string> members;
};

struct SemanticHover {
    SourceSpan span;
    std::optional<std::string> name;
    std::string type;
};

/** Immutable, source-qualified facts for an editor or the analysis protocol. */
struct SemanticFacts {
    OrderedMap<std::string, SemanticSymbol> symbols;
    std::vector<SemanticOccurrence> occurrences;

    /** The type at [offset] of [source], and the name it binds. */
    std::optional<SemanticHover> hover(const std::string& source, int32_t offset) const;
    /** Where what is named at [offset] is declared. */
    std::optional<SourceSpan> definition(const std::string& source, int32_t offset) const;
    /** What may be written at [offset] starting with [prefix]: the receiver's members, else the variables in scope. Only at a recorded occurrence. */
    std::vector<SemanticSymbol> complete(const std::string& source, int32_t offset, const std::string& prefix = "") const;

    /** All of [values]: a symbol id the later facts also define takes their symbol. */
    static SemanticFacts merge(const std::vector<SemanticFacts>& values);
    /** What [table]'s recorder recorded while resolving [root], located in the written [sources]. */
    static SemanticFacts from(const SymbolTable& table, const std::vector<std::pair<SourceUnit, Program>>& sources, const std::string& root);

    /** The narrowest occurrence covering [offset]; the first of equal ones. */
    const SemanticOccurrence* occurrence(const std::string& source, int32_t offset) const;
};

}  // namespace azora
