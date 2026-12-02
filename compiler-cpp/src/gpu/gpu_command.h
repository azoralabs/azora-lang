// The command line's GPU side: `azora check` on a GPU source and
// `azora compile <metallib|spv|dxil>`, which renders shader source and hands it
// to the platform toolchain.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace azora {
namespace GpuCommand {

extern const char* const usage;

/** Whether `compile [arguments]` names a GPU target or a GPU source file. */
bool handlesCompile(const std::vector<std::string>& arguments);

/** Whether `check [arguments]` names a GPU source file. */
bool handlesCheck(const std::vector<std::string>& arguments);

/** Checks one GPU source file: `<file> [--import-path <folder>]...`. */
void check(const std::vector<std::string>& arguments);

/**
 * Compiles one entry point (`--entry`), or every entry point of the file: Metal
 * puts them all in one library, SPIR-V and DXIL write one `<file>.<entry>.<ext>`
 * module each. [run] starts a toolchain command (program first) and answers its
 * exit status.
 */
void compile(const std::vector<std::string>& arguments, const std::function<int(const std::vector<std::string>&)>& run);

}  // namespace GpuCommand
}  // namespace azora
