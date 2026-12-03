// Roots other than `main` - an exported global, a test - keep the globals and
// functions they reach, and nothing else.
#include "unit.h"

#include "ir/ir.h"
#include "ir/ir_optimizer.h"

#include <set>

using namespace azora;

namespace {

Arena arena;

template <class T>
T* node(T value) {
    return make(arena, std::move(value));
}

IrExpr call(const std::string& name) { return node(IrExprCall{name, {}, IrTypes::intType(), {}}); }

IrStmt fin(const std::string& name, IrExpr value) {
    IrStmtFinDecl declaration;
    declaration.name = name;
    declaration.type = IrTypes::intType();
    declaration.initializer = value;
    return node(std::move(declaration));
}

IrTopLevel function(const std::string& name, IrExpr value) {
    IrFunction made;
    made.name = name;
    made.returnType = IrTypes::intType();
    made.body = {IrStmt(node(IrStmtReturn{value}))};
    return node(IrTopLevelFunc{std::move(made)});
}

/** `fin base = seed()`, `seed`, `build` (which reads `base`) and `unused`, then [root]; optimized. */
IrProgram optimized(IrTopLevel root) {
    IrProgram program;
    program.items = {
        node(IrTopLevelGlobal{fin("base", call("seed")), std::nullopt}),
        function("seed", node(IrExprIntLiteral{42, IrTypes::intType(), std::nullopt})),
        function("build", node(IrExprVar{"base", IrTypes::intType()})),
        function("unused", node(IrExprIntLiteral{0, IrTypes::intType(), std::nullopt})),
        root,
    };
    return IrOptimizer(&arena).optimize(program);
}

std::set<std::string> functions(const IrProgram& program) {
    std::set<std::string> out;
    for (const IrTopLevel& item : program.items) {
        if (auto* f = as<IrTopLevelFunc>(item)) out.insert(f->function.name);
    }
    return out;
}

std::set<std::string> globals(const IrProgram& program) {
    std::set<std::string> out;
    for (const IrStmt& global : program.globals()) out.insert(as<IrStmtFinDecl>(global)->name);
    return out;
}

using Names = std::set<std::string>;

}  // namespace

TEST(anExportedGlobalKeepsWhatItsInitializerReaches) {
    IrProgram program = optimized(node(IrTopLevelGlobal{fin("exported", call("build")), "exported"}));
    EXPECT((functions(program) == Names{"seed", "build"}));
    EXPECT((globals(program) == Names{"base", "exported"}));
    std::optional<std::string> last;
    for (const IrTopLevel& item : program.items) {
        if (auto* global = as<IrTopLevelGlobal>(item)) last = global->exportName;
    }
    EXPECT_EQ(std::optional<std::string>("exported"), last);
}

TEST(aTestKeepsTheGlobalsAndFunctionsItReaches) {
    IrTopLevelTest test;
    test.name = "global dependencies";
    test.body = {IrStmt(node(IrStmtExprStmt{node(IrExprVar{"base", IrTypes::intType()})}))};
    IrProgram program = optimized(node(std::move(test)));
    EXPECT((functions(program) == Names{"seed"}));
    EXPECT((globals(program) == Names{"base"}));
    int tests = 0;
    for (const IrTopLevel& item : program.items) tests += as<IrTopLevelTest>(item) != nullptr;
    EXPECT_EQ(1, tests);
}
