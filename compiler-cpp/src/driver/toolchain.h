// The C toolchain that builds and links LLVM text, and what a native test driver
// needs from a module.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace azora {

/** The clang to build with: `AZORA_CLANG` when set, else `clang`, as a path or found on PATH. */
std::optional<std::string> findClang();

/** What every program links with on this system. */
std::vector<std::string> systemLinkFlags();

/** The symbol of every `define void @test_…()` at the start of a line of [llvm], in order. */
std::vector<std::string> testSymbols(const std::string& llvm);

/** [llvm] with the program's own `main` renamed `__az_user_main`, so a driver can supply the entry point. */
std::string withRenamedMain(const std::string& llvm);

}  // namespace azora
