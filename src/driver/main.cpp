// The `azora` program: the native command line, and the hidden command the
// test cases use (`__case`, tests/cases).
#include "base/stack_guard.h"
#include "driver/case_runner.h"
#include "driver/cli.h"

#include <string>
#include <vector>

int main(int argc, char** argv) {
    azora::initStackGuard();
    std::vector<std::string> args(argv + 1, argv + argc);
    if (!args.empty() && args[0] == "__case") return azora::runCases({args.begin() + 1, args.end()});
    return azora::runCli(args);
}
