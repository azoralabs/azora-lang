// The import a fix adds, the name a diagnostic suggests, its code, and the
// positions its spans stand for.
#include "unit.h"

#include "diagnostics/diagnostics.h"
#include "diagnostics/import_edit_planner.h"
#include "diagnostics/source_model.h"
#include "diagnostics/suggestions.h"

#include <set>

using namespace azora;

namespace {

/** [source] with the planned import added, or none when it needs none. */
std::optional<std::string> withImport(const std::string& source, const std::string& module, const std::string& symbol) {
    std::optional<PlannedImportEdit> edit = ImportEditPlanner::plan(source, module, symbol);
    if (!edit) return std::nullopt;
    return source.substr(0, (size_t)edit->start) + edit->replacement + source.substr((size_t)edit->endExclusive);
}

const std::vector<std::string> names = {"Experimental", "Stable", "Deprecated", "Serializable"};
const std::optional<std::string> none;

std::optional<std::string> some(const char* text) { return std::string(text); }

}  // namespace

TEST(anImportGoesAfterTheModuleHeader) {
    EXPECT_EQ(some("module app.main\n\nimport std.io::println\n\nfunc main() {}"),
              withImport("module app.main\n\nfunc main() {}", "std.io", "println"));
}

TEST(aSelectionIsJoinedWithBraces) {
    EXPECT_EQ(some("import std.io::{print, println}\nfunc main() {}"),
              withImport("import std.io::print\nfunc main() {}", "std.io", "println"));
}

TEST(anImportedSymbolIsNotImportedAgain) {
    EXPECT_EQ(none, withImport("import std.io::{print, println}\n", "std.io", "println"));
}

TEST(swappedLettersFindTheName) { EXPECT_EQ(some("Experimental"), closestName("Experiemntal", names)); }

TEST(aChangeOfCaseIsCloserThanAnyOtherEdit) { EXPECT_EQ(some("Stable"), closestName("stable", names)); }

TEST(aWordTooFarFromEveryNameFindsNothing) { EXPECT_EQ(none, closestName("Frobnicate", names)); }

TEST(theNameItselfIsNotASuggestion) { EXPECT_EQ(none, closestName("Stable", {"Stable"})); }

TEST(aShortNameAllowsOneEdit) {
    EXPECT_EQ(some("abs"), closestName("abd", {"abs", "max"}));
    EXPECT_EQ(none, closestName("xyz", {"abs", "max"}));
}

TEST(theSentenceIsEmptyWithoutASuggestion) {
    EXPECT_EQ(" - did you mean '@Stable'?", didYouMean("Stabel", names, [](const std::string& name) { return "@" + name; }));
    EXPECT_EQ("", didYouMean("Frobnicate", names));
}

TEST(everyDiagnosticCodeIsRegisteredOnce) {
    std::set<std::string> codes;
    for (const DiagnosticDescriptor& descriptor : DiagnosticRegistry::descriptors()) codes.insert(descriptor.code);
    EXPECT(!codes.empty());
    EXPECT_EQ(codes.size(), DiagnosticRegistry::descriptors().size());
}

TEST(positionsRoundTripInEveryEncoding) {
    // `a😀\r\nβx\n`: eight UTF-16 units, the emoji taking two.
    StringLineIndex index("a\xF0\x9F\x98\x80\r\n\xCE\xB2x\n");
    for (PositionEncoding encoding : {PositionEncoding::UTF16, PositionEncoding::UTF8, PositionEncoding::UTF32}) {
        for (int32_t offset : {0, 1, 3, 5, 6, 8}) EXPECT_EQ(std::optional<int32_t>(offset), index.offset(index.position(offset, encoding), encoding));
    }
    auto character = [&](int32_t offset, PositionEncoding encoding) { return index.position(offset, encoding).character; };
    EXPECT_EQ(3, character(3, PositionEncoding::UTF16));
    EXPECT_EQ(5, character(3, PositionEncoding::UTF8));
    EXPECT_EQ(2, character(3, PositionEncoding::UTF32));
    EXPECT_EQ(1, index.position(5).line);
    EXPECT_EQ(0, index.position(5).character);
}
