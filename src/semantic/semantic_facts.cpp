// Semantic facts for tooling (see semantic_facts.h).
#include "semantic/semantic_facts.h"

#include "base/text.h"
#include "frontend/ast_util.h"
#include "frontend/lexer.h"
#include "semantic/symbol_table.h"

#include <algorithm>
#include <map>
#include <unordered_set>

namespace azora {

namespace {

/** The node [expr] is, as an identity. */
const void* nodeOf(const Expr& expr) {
    return std::visit(
        [](auto node) -> const void* {
            if constexpr (std::is_same_v<decltype(node), std::monostate>) {
                return nullptr;
            } else {
                return node;
            }
        },
        expr.v);
}

/** The receiver of a member read or method call, or none. */
Expr targetOf(const Expr& expr) {
    if (const ExprMember* member = as<ExprMember>(expr)) return member->target;
    if (const ExprMethodCall* call = as<ExprMethodCall>(expr)) return call->target;
    return Expr{};
}

/** The name an expression is written with: an identifier, a callee, a member, or none. */
std::optional<std::string> nameOf(const Expr& expr) {
    switch (expr.kind()) {
        case ExprKind::Identifier: return cast<ExprIdentifier>(expr).name;
        case ExprKind::Call: return cast<ExprCall>(expr).callee;
        case ExprKind::Member: return cast<ExprMember>(expr).name;
        case ExprKind::MethodCall: return cast<ExprMethodCall>(expr).name;
        case ExprKind::UpperScopeAccess: return cast<ExprUpperScopeAccess>(expr).name;
        default: return std::nullopt;
    }
}

/** A declared name as written: without its module qualification or mangling. */
std::string surface(const std::string& name) {
    if (ModuleQualifiedSymbol::isQualified(name)) return substringAfterLast(ModuleQualifiedSymbol::symbol(name), "__");
    return substringAfterLast(name, "__");
}

/** A type as an editor shows it: declared names as written. */
std::string display(const IrType& type) {
    if (const IrTypeNamed* named = irAs<IrTypeNamed>(type)) {
        std::string out = surface(named->name);
        if (named->args.empty()) return out;
        out += "<";
        for (size_t i = 0; i < named->args.size(); i++) {
            if (i > 0) out += ", ";
            out += display(named->args[i]);
        }
        return out + ">";
    }
    if (const IrTypeArray* array = irAs<IrTypeArray>(type)) {
        return "Array<" + display(array->element) + (array->size ? ", " + str((long long)*array->size) : std::string()) + ">";
    }
    if (const IrTypePointer* pointer = irAs<IrTypePointer>(type)) return display(pointer->inner) + (pointer->mutable_ ? "^" : "*");
    if (const IrTypeNullable* nullable = irAs<IrTypeNullable>(type)) return display(nullable->inner) + "?";
    return toString(type);
}

/** [type] without the pointers and optionals around it. */
IrType unwrap(const IrType& type) {
    if (const IrTypePointer* pointer = irAs<IrTypePointer>(type)) return unwrap(pointer->inner);
    if (const IrTypeNullable* nullable = irAs<IrTypeNullable>(type)) return unwrap(nullable->inner);
    return type;
}

/** A function or method as written in one source. */
struct WrittenDeclaration {
    const SourceUnit* source = nullptr;
    std::string name;
    std::string shownName;
    int32_t line = 0;
    std::optional<SourceSpan> span;
    std::vector<std::string> params;
};

/** Locates resolved declarations and uses in the written sources. Tokens locate what was resolved; they never select a binding. */
struct DeclarationRegistry {
    DeclarationRegistry(const std::vector<std::pair<SourceUnit, Program>>& sources, std::string root);

    const WrittenDeclaration* function(const std::string& name) const;
    const WrittenDeclaration* owner(const SemanticOwner& owner) const;
    std::optional<SourceSpan> field(const std::string& owner, const std::string& name) const;
    std::optional<SourceSpan> variable(const WrittenDeclaration& owner, const ResolvedVariableDeclaration& declaration) const;
    std::optional<SourceSpan> occurrence(const WrittenDeclaration& owner, const ResolvedOccurrence& raw) const;

    const Token* token(const SourceUnit& source, int32_t line, int32_t column, const std::string& name) const;
    std::optional<SourceSpan> span(const Token& token, const SourceUnit& source) const;
    std::vector<const Token*> bodyTokens(const SourceUnit& source, int32_t line, int32_t column) const;

    std::string root;
    std::vector<WrittenDeclaration> functions;
    std::map<std::pair<std::string, std::string>, SourceSpan> fields;
    std::unordered_map<std::string, std::vector<Token>> tokens;
    std::unordered_map<std::string, StringLineIndex> indexes;
};

DeclarationRegistry::DeclarationRegistry(const std::vector<std::pair<SourceUnit, Program>>& sources, std::string rootId) : root(std::move(rootId)) {
    for (const auto& [source, program] : sources) {
        tokens.insert_or_assign(source.id, Lexer(source.text).tokenize());
        indexes.insert_or_assign(source.id, StringLineIndex(source.text));
    }
    for (const auto& [source, program] : sources) {
        const SourceUnit* unit = &source;
        const std::optional<std::string>& moduleName = program.moduleName;
        auto names = [&](const std::string& name) {
            std::vector<std::string> out = {name};
            if (moduleName) {
                out.push_back(replaceAll(*moduleName, ".", "__") + "__" + name);
                out.push_back(ModuleQualifiedSymbol::create(*moduleName, name));
            }
            return out;
        };
        auto add = [&](const FuncDecl& func, const std::string* owner) {
            std::string canonical = owner ? *owner + "_" + func.name : func.name;
            std::string shown = substringAfterLast(func.name, "__");
            const Token* written = token(*unit, func.line, func.column, shown);
            std::optional<SourceSpan> location = written ? span(*written, *unit) : std::nullopt;
            std::vector<std::string> params;
            for (const Param& param : func.params) params.push_back(param.name);
            for (const std::string& name : names(canonical)) {
                functions.push_back(WrittenDeclaration{unit, name, shown, func.line, location, params});
            }
        };
        for (const TopLevel& item : program.items) {
            if (const TopLevelFunc* func = as<TopLevelFunc>(item)) {
                add(func->decl, nullptr);
            } else if (const TopLevelImpl* impl = as<TopLevelImpl>(item)) {
                for (const FuncDecl& method : impl->methods) add(method, &impl->typeName);
            } else if (const TopLevelPack* pack = as<TopLevelPack>(item)) {
                std::vector<const Token*> packTokens = bodyTokens(*unit, pack->line, pack->column);
                for (const PackField& field : pack->fields) {
                    // Require the field-declaration colon, excluding references in defaults.
                    const Token* only = nullptr;
                    int32_t count = 0;
                    for (size_t index = 0; index < packTokens.size(); index++) {
                        if (packTokens[index]->lexeme == field.name && index + 1 < packTokens.size() && packTokens[index + 1]->type == TokenType::COLON) {
                            only = packTokens[index];
                            count++;
                        }
                    }
                    if (count != 1) continue;
                    std::optional<SourceSpan> location = span(*only, *unit);
                    if (!location) continue;
                    for (const std::string& name : names(pack->name)) fields.insert_or_assign({name, field.name}, *location);
                }
            }
        }
    }
}

const WrittenDeclaration* DeclarationRegistry::function(const std::string& name) const {
    std::vector<const WrittenDeclaration*> exact;
    for (const WrittenDeclaration& declaration : functions) {
        if (declaration.name == name) exact.push_back(&declaration);
    }
    std::vector<const WrittenDeclaration*> preferred;
    for (const WrittenDeclaration* declaration : exact) {
        if (declaration->source->id == root) preferred.push_back(declaration);
    }
    if (preferred.empty()) preferred = exact;
    // Distinct by source and span: one declaration may be listed under each of its names.
    std::vector<const WrittenDeclaration*> distinct;
    for (const WrittenDeclaration* declaration : preferred) {
        bool seen = false;
        for (const WrittenDeclaration* kept : distinct) {
            seen = seen || (kept->source->id == declaration->source->id && kept->span == declaration->span);
        }
        if (!seen) distinct.push_back(declaration);
    }
    return distinct.size() == 1 ? distinct[0] : nullptr;
}

const WrittenDeclaration* DeclarationRegistry::owner(const SemanticOwner& owner) const {
    const WrittenDeclaration* declaration = function(owner.name);
    return declaration && declaration->line == owner.line ? declaration : nullptr;
}

std::optional<SourceSpan> DeclarationRegistry::field(const std::string& owner, const std::string& name) const {
    auto found = fields.find({owner, name});
    if (found == fields.end()) return std::nullopt;
    return found->second;
}

std::optional<SourceSpan> DeclarationRegistry::variable(const WrittenDeclaration& owner, const ResolvedVariableDeclaration& declaration) const {
    // Parameters have no AST coordinates; locate their name in this function's signature.
    if (declaration.line == owner.line && std::find(owner.params.begin(), owner.params.end(), declaration.name) != owner.params.end()) {
        const std::vector<Token>& all = tokens.at(owner.source->id);
        size_t start = 0;
        while (start < all.size() && !(all[start].line >= owner.line && all[start].type == TokenType::L_PAREN)) start++;
        if (start < all.size()) {
            std::vector<const Token*> signature;
            int32_t depth = 0;
            for (size_t index = start; index < all.size(); index++) {
                const Token& value = all[index];
                if (value.type == TokenType::L_PAREN) depth++;
                if (value.type == TokenType::R_PAREN) depth--;
                if (!(depth > 0 || value.type == TokenType::L_PAREN)) break;
                signature.push_back(&value);
            }
            const Token* only = nullptr;
            int32_t count = 0;
            for (size_t index = 0; index < signature.size(); index++) {
                if (signature[index]->lexeme != declaration.name || index + 1 >= signature.size()) continue;
                TokenType next = signature[index + 1]->type;
                if (next == TokenType::COLON || next == TokenType::AMP || next == TokenType::BANG) {
                    only = signature[index];
                    count++;
                }
            }
            if (count != 1) return std::nullopt;
            return span(*only, *owner.source);
        }
    }
    const Token* written = token(*owner.source, declaration.line, declaration.column, declaration.name);
    return written ? span(*written, *owner.source) : std::nullopt;
}

std::optional<SourceSpan> DeclarationRegistry::occurrence(const WrittenDeclaration& owner, const ResolvedOccurrence& raw) const {
    if (raw.line < 1 || raw.column < 1) return std::nullopt;
    const SourceUnit& source = *owner.source;
    const StringLineIndex& index = indexes.at(source.id);
    std::optional<int32_t> start = index.offset(SourcePosition::of(raw.line - 1, raw.column - 1));
    if (!start) return std::nullopt;
    // Use the actual written name token rather than a transformed internal spelling.
    if (raw.name) {
        std::string shown = surface(*raw.name);
        for (const Token& candidate : tokens.at(source.id)) {
            if (candidate.line != raw.line || candidate.column < raw.column) continue;
            bool matched = raw.receiver ? candidate.lexeme == shown
                                        : candidate.column == raw.column && (candidate.lexeme == shown || contains(*raw.name, candidate.lexeme));
            if (matched) return span(candidate, source);
        }
        // Never attach a generated identifier to an unrelated token on the same line.
        return std::nullopt;
    }
    int32_t end = std::min(*start + raw.length, (int32_t)index.text.size());
    if (end > *start) return SourceSpan::of(source.id, *start, end);
    return std::nullopt;
}

const Token* DeclarationRegistry::token(const SourceUnit& source, int32_t line, int32_t column, const std::string& name) const {
    for (const Token& candidate : tokens.at(source.id)) {
        if (candidate.line == line && candidate.lexeme == name && (column <= 0 || candidate.column >= column)) return &candidate;
    }
    return nullptr;
}

std::optional<SourceSpan> DeclarationRegistry::span(const Token& token, const SourceUnit& source) const {
    const StringLineIndex& index = indexes.at(source.id);
    std::optional<int32_t> start = index.offset(SourcePosition::of(token.line - 1, std::max(token.column - 1, 0)));
    if (!start) return std::nullopt;
    return SourceSpan::of(source.id, *start, std::min(*start + u16len(token.lexeme), (int32_t)index.text.size()));
}

std::vector<const Token*> DeclarationRegistry::bodyTokens(const SourceUnit& source, int32_t line, int32_t column) const {
    const std::vector<Token>& all = tokens.at(source.id);
    size_t from = 0;
    while (from < all.size() && (all[from].line < line || (all[from].line == line && all[from].column < column))) from++;
    while (from < all.size() && all[from].type != TokenType::L_BRACE) from++;
    std::vector<const Token*> body;
    int32_t depth = 0;
    for (size_t index = from; index < all.size(); index++) {
        const Token& value = all[index];
        if (value.type == TokenType::L_BRACE) depth++;
        if (value.type == TokenType::R_BRACE) depth--;
        if (!(depth > 0 || value.type == TokenType::L_BRACE)) break;
        body.push_back(&value);
    }
    return body;
}

}  // namespace

// -- SemanticFactRecorder --------------------------------------------------------------

void SemanticFactRecorder::folded(const Expr& replacement, const ExprCall& original) {
    // What an earlier fold produced, folded again, still stands for the call written.
    auto earlier = folds.find(static_cast<const void*>(&original));
    const ExprCall* written = earlier != folds.end() ? earlier->second : &original;
    if (written->column > 0) folds[nodeOf(replacement)] = written;
}

const ExprCall* SemanticFactRecorder::foldedCall(const Expr& expr) const {
    auto found = folds.find(nodeOf(expr));
    return found == folds.end() ? nullptr : found->second;
}

void SemanticFactRecorder::reset() {
    owner.reset();
    variableIds.clear();
    declarations.clear();
    occurrences.clear();
    expressions.clear();
    references.clear();
}

std::optional<SemanticOwner> SemanticFactRecorder::enterOwner(const std::string& name, int32_t line) {
    std::optional<SemanticOwner> previous = owner;
    owner = SemanticOwner{name, line};
    return previous;
}

std::string SemanticFactRecorder::id(const VariableSymbol& symbol) {
    auto [entry, added] = variableIds.try_emplace(&symbol, (int32_t)variableIds.size());
    (void)added;
    return "local:" + str(entry->second);
}

std::vector<std::pair<std::string, ResolvedVisibleVariable>> SemanticFactRecorder::visibleOf(
    const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible) {
    std::vector<std::pair<std::string, ResolvedVisibleVariable>> out;
    out.reserve(visible.size());
    for (const auto& [spelling, variable] : visible) {
        out.emplace_back(spelling, ResolvedVisibleVariable{id(*variable), variable->name, variable->type});
    }
    return out;
}

void SemanticFactRecorder::declaration(const VariableSymbol& symbol, int32_t line, int32_t column, int32_t length) {
    if (!enabled || !owner) return;
    declarations.push_back(ResolvedVariableDeclaration{*owner, id(symbol), symbol.name, symbol.type, line, column, length});
}

void SemanticFactRecorder::reference(const Expr& expr, const VariableSymbol& symbol) {
    if (enabled) references[nodeOf(expr)] = id(symbol);
}

void SemanticFactRecorder::reference(const Expr& expr, const FunctionSymbol& symbol) {
    if (enabled) references[nodeOf(expr)] = "function:" + symbol.name;
}

void SemanticFactRecorder::callable(const Expr& expr, const FunctionSymbol& symbol, const IrType& receiverType) {
    reference(expr, symbol);
    if (receiverType && enabled) {
        Expr target = targetOf(expr);
        if (target) expressions[nodeOf(target)] = receiverType;
    }
}

void SemanticFactRecorder::expression(const Expr& expr, const IrType& type, const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible) {
    if (!enabled || !owner) return;
    if (type) expressions[nodeOf(expr)] = type;
    IrType receiver;
    if (Expr target = targetOf(expr)) {
        auto found = expressions.find(nodeOf(target));
        if (found != expressions.end()) receiver = found->second;
    }
    std::optional<std::string> symbol;
    auto reference = references.find(nodeOf(expr));
    if (reference != references.end()) symbol = reference->second;
    ResolvedOccurrence occurrence{*owner, expr.line(), expr.column(), expr.length(), nameOf(expr), type, symbol, receiver, {}};
    occurrence.visible = visibleOf(visible);
    occurrences.push_back(std::move(occurrence));
}

void SemanticFactRecorder::checkpoint(int32_t line, int32_t column, const OrderedMap<std::string, std::shared_ptr<VariableSymbol>>& visible) {
    if (!enabled || !owner) return;
    ResolvedOccurrence occurrence{*owner, line, column, 0, std::nullopt, IrType{}, std::nullopt, IrType{}, {}};
    occurrence.visible = visibleOf(visible);
    occurrences.push_back(std::move(occurrence));
}

// -- SemanticFacts ---------------------------------------------------------------------

const SemanticOccurrence* SemanticFacts::occurrence(const std::string& source, int32_t offset) const {
    const SemanticOccurrence* best = nullptr;
    for (const SemanticOccurrence& at : occurrences) {
        if (at.span.source != source || offset < at.span.start || offset >= at.span.endExclusive) continue;
        if (!best || at.span.endExclusive - at.span.start < best->span.endExclusive - best->span.start) best = &at;
    }
    return best;
}

std::optional<SemanticHover> SemanticFacts::hover(const std::string& source, int32_t offset) const {
    const SemanticOccurrence* at = occurrence(source, offset);
    if (!at) return std::nullopt;
    const SemanticSymbol* symbol = at->symbol ? symbols.get(*at->symbol) : nullptr;
    std::optional<std::string> type = at->type;
    if (!type && symbol) type = symbol->type;
    if (!type) return std::nullopt;
    return SemanticHover{at->span, symbol ? std::optional<std::string>(symbol->name) : std::nullopt, *type};
}

std::optional<SourceSpan> SemanticFacts::definition(const std::string& source, int32_t offset) const {
    const SemanticOccurrence* at = occurrence(source, offset);
    if (!at || !at->symbol) return std::nullopt;
    const SemanticSymbol* symbol = symbols.get(*at->symbol);
    return symbol ? symbol->declaration : std::nullopt;
}

std::vector<SemanticSymbol> SemanticFacts::complete(const std::string& source, int32_t offset, const std::string& prefix) const {
    const SemanticOccurrence* at = occurrence(source, offset);
    if (!at) return {};
    const std::vector<std::string>& ids = !at->members.empty() ? at->members : at->visible;
    std::vector<SemanticSymbol> out;
    std::unordered_set<std::string> names;
    for (const std::string& id : ids) {
        const SemanticSymbol* symbol = symbols.get(id);
        if (!symbol || !startsWith(symbol->name, prefix)) continue;
        if (names.insert(symbol->name).second) out.push_back(*symbol);
    }
    std::stable_sort(out.begin(), out.end(), [](const SemanticSymbol& a, const SemanticSymbol& b) { return compareUtf16(a.name, b.name) < 0; });
    return out;
}

SemanticFacts SemanticFacts::merge(const std::vector<SemanticFacts>& values) {
    SemanticFacts out;
    for (const SemanticFacts& facts : values) {
        for (const auto& [id, symbol] : facts.symbols) out.symbols.set(id, symbol);
    }
    // Distinct occurrences: equal in every field.
    std::unordered_set<std::string> seen;
    for (const SemanticFacts& facts : values) {
        for (const SemanticOccurrence& at : facts.occurrences) {
            std::string key = at.span.source + "\x1f" + str(at.span.start) + "\x1f" + str(at.span.endExclusive) + "\x1f" +
                              (at.type ? "+" + *at.type : "-") + "\x1f" + (at.symbol ? "+" + *at.symbol : "-") + "\x1f" + join(at.visible, "\x1e") +
                              "\x1f" + join(at.members, "\x1e");
            if (seen.insert(key).second) out.occurrences.push_back(at);
        }
    }
    return out;
}

SemanticFacts SemanticFacts::from(const SymbolTable& table, const std::vector<std::pair<SourceUnit, Program>>& sources, const std::string& root) {
    DeclarationRegistry registry(sources, root);
    OrderedMap<std::string, SemanticSymbol> symbols;
    std::vector<SemanticOccurrence> occurrences;
    auto localId = [&](const std::string& id) { return root + "#" + id; };
    auto function = [&](const std::string& name) {
        std::string id = "function:" + name;
        if (!symbols.contains(id)) {
            if (const FunctionSymbol* signature = table.lookupFunction(name)) {
                const WrittenDeclaration* declaration = registry.function(name);
                std::string type = "(";
                for (size_t i = 0; i < signature->params.size(); i++) {
                    if (i > 0) type += ", ";
                    type += signature->params[i].first + ": " + display(signature->params[i].second);
                }
                type += ") -> " + display(signature->returnType);
                symbols.set(id, SemanticSymbol{id, declaration ? declaration->shownName : surface(name), "function", type,
                                               declaration ? declaration->span : std::nullopt});
            }
        }
        return id;
    };
    std::vector<std::string> functionNames = table.allFunctionNames();
    for (const std::string& name : functionNames) function(name);
    for (const ResolvedVariableDeclaration& declaration : table.semanticFacts.declarations) {
        const WrittenDeclaration* source = registry.owner(declaration.owner);
        if (!source) continue;
        std::optional<SourceSpan> span = registry.variable(*source, declaration);
        std::string id = localId(declaration.id);
        symbols.set(id, SemanticSymbol{id, declaration.name, "variable", display(declaration.type), span});
        if (span) occurrences.push_back(SemanticOccurrence{*span, display(declaration.type), id, {}, {}});
    }
    for (const ResolvedOccurrence& raw : table.semanticFacts.occurrences) {
        const WrittenDeclaration* source = registry.owner(raw.owner);
        if (!source) continue;
        std::optional<SourceSpan> span = registry.occurrence(*source, raw);
        if (!span) continue;
        std::vector<std::string> visible;
        for (const auto& [spelling, variable] : raw.visible) {
            std::string id = localId(variable.id);
            if (!symbols.contains(id)) symbols.set(id, SemanticSymbol{id, variable.name, "variable", display(variable.type), std::nullopt});
            visible.push_back(id);
        }
        std::optional<std::string> symbol;
        if (raw.symbol) symbol = startsWith(*raw.symbol, "local:") ? localId(*raw.symbol) : *raw.symbol;
        std::vector<std::string> memberIds;
        IrType unwrapped = unwrap(raw.receiver);
        const IrTypeNamed* receiver = irAs<IrTypeNamed>(unwrapped);
        const StructType* type = receiver ? table.lookupStruct(receiver->name) : nullptr;
        if (type) {
            for (const StructField& field : type->fields) {
                if (!(field.visibility == Visibility{}) || startsWith(field.name, "_")) continue;
                std::string id = "field:" + receiver->name + "." + field.name;
                IrType fieldType = field.typeParamIndex >= 0 && (size_t)field.typeParamIndex < receiver->args.size()
                                       ? receiver->args[(size_t)field.typeParamIndex]
                                       : field.type;
                symbols.set(id, SemanticSymbol{id, field.name, "field", display(fieldType), registry.field(receiver->name, field.name)});
                memberIds.push_back(id);
                if (raw.name == field.name && raw.type && !symbol) symbol = id;
            }
            std::string methodPrefix = receiver->name + "_";
            for (const std::string& name : functionNames) {
                if (!startsWith(name, methodPrefix)) continue;
                const FunctionSymbol* method = table.lookupFunction(name);
                if (!method || !(method->visibility == Visibility{})) continue;
                std::string id = function(name);
                const SemanticSymbol* original = symbols.get(id);
                if (!original) continue;
                if (original->declaration && !startsWith(original->name, "_")) memberIds.push_back(id);
            }
        }
        if (symbol && startsWith(*symbol, "function:")) function(removePrefix(*symbol, "function:"));
        occurrences.push_back(SemanticOccurrence{*span, raw.type ? std::optional<std::string>(display(raw.type)) : std::nullopt, symbol, visible, memberIds});
    }
    SemanticFacts out;
    out.symbols = std::move(symbols);
    // Distinct by span, type and symbol: the first occurrence of each wins.
    std::unordered_set<std::string> seen;
    for (SemanticOccurrence& at : occurrences) {
        std::string key = at.span.source + "\x1f" + str(at.span.start) + "\x1f" + str(at.span.endExclusive) + "\x1f" +
                          (at.type ? "+" + *at.type : "-") + "\x1f" + (at.symbol ? "+" + *at.symbol : "-");
        if (seen.insert(key).second) out.occurrences.push_back(std::move(at));
    }
    return out;
}

}  // namespace azora
