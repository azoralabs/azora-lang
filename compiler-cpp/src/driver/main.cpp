// The `azora` program: the native command line, and the hidden commands the
// differential checks and the test cases use (CPP_PORT_PLAN.md §8, §10).
#include "base/stack_guard.h"
#include "driver/case_runner.h"
#include "driver/cli.h"
#include "driver/parse_job.h"

#include <string>
#include <vector>

int main(int argc, char** argv) {
    azora::initStackGuard();
    if (argc >= 3 && std::string(argv[1]) == "__parse-job") return azora::runParseJob(argv[2]);
    std::vector<std::string> args(argv + 1, argv + argc);
    if (!args.empty() && args[0] == "__case") return azora::runCases({args.begin() + 1, args.end()});
    return azora::runCli(args);
}
