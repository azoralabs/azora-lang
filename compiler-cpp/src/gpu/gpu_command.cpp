// The command line's GPU side (see gpu_command.h).
#include "gpu/gpu_command.h"

#include "base/failure.h"
#include "base/fs.h"
#include "base/numbers.h"
#include "base/text.h"
#include "gpu/gpu_module.h"
#include "gpu/gpu_program.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>

namespace azora {
namespace GpuCommand {

const char* const usage =
    "azora compile <metallib|spv|dxil> <file.az> [--entry <name>] [--profile <profile>] [--metal-standard <metalX.Y>] [--import-path <folder>]... "
    "[-o <file>] [--emit-source]";

namespace {

/** A mistake in the command line: reported as its message alone. */
[[noreturn]] void failUsage(const std::string& message) { failArgument(message); }

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLower(char c) { return c >= 'a' && c <= 'z'; }

/** [text] from [at] is one or more digits, then `.`, then one or more digits, to its end. */
bool version(const std::string& text, size_t at) {
    size_t dot = text.find('.', at);
    if (dot == std::string::npos || dot == at || dot + 1 == text.size()) return false;
    for (size_t i = at; i < text.size(); i++) {
        if (i != dot && !isDigit(text[i])) return false;
    }
    return true;
}

/** `vulkan<major>.<minor>`. */
bool vulkanProfile(const std::string& text) { return startsWith(text, "vulkan") && version(text, 6); }
/** `<major>.<minor>`. */
bool shaderModel(const std::string& text) { return version(text, 0); }
/** A lower-case SDK name such as `macosx` or `iphoneos17.0`. */
bool metalSdk(const std::string& text) {
    if (text.empty() || !isLower(text[0])) return false;
    for (char c : text) {
        if (!isLower(c) && !isDigit(c) && c != '.') return false;
    }
    return true;
}
/** `metal<major>.<minor>`. */
bool metalStandard(const std::string& text) { return startsWith(text, "metal") && version(text, 5); }

std::string stem(const std::string& path) { return substringBeforeLast(path, "."); }

std::string normalizePath(const std::string& path) { return path; }

/** The file's text, malformed UTF-8 replaced as text decoding replaces it. */
std::optional<std::string> readText(const std::string& path) {
    std::optional<std::string> bytes = readFile(path);
    if (!bytes) return std::nullopt;
    return encodeUtf8(decodeUtf8(*bytes));
}

bool isGpuFile(const std::string& path) {
    if (endsWith(path, ".azgpu")) return true;
    if (!endsWith(path, ".az")) return false;
    std::optional<std::string> text = readText(path);
    return text && GpuModule::isGpuSource(*text);
}

std::string read(const std::string& path) {
    if (!endsWith(path, ".az") && !endsWith(path, ".azgpu")) failUsage("GPU compilation expects an Azora source file");
    std::optional<std::string> text = readText(path);
    if (!text) failUsage("cannot read '" + path + "'");
    return *text;
}

bool isDirectoryEntry(const std::string& path) { return entryKind(path) == std::optional<std::string>("Directory"); }

struct Options {
    GpuTarget target;
    std::string path;
    std::optional<std::string> entry;
    std::string profile;
    std::string output;
    bool emitSource = false;
    std::optional<std::string> metalStandard;
    bool explicitOutput = false;
    std::vector<std::string> importPaths;
};

bool valueFlag(const std::string& argument) {
    return argument == "--entry" || argument == "--profile" || argument == "--metal-standard" || argument == "-o";
}

/** The argument after [index] when there is one and it is not an option. */
std::optional<std::string> optionValue(const std::vector<std::string>& arguments, size_t index) {
    if (index >= arguments.size() || startsWith(arguments[index], "-")) return std::nullopt;
    return arguments[index];
}

Options parse(const std::vector<std::string>& arguments) {
    std::optional<GpuTarget> target = arguments.empty() ? std::nullopt : gpuTargetFromArgument(arguments[0]);
    if (!target) failUsage(usage);
    std::map<std::string, std::string> flags;
    std::vector<std::string> importPaths;
    std::vector<std::string> positional;
    bool emitSource = false;
    size_t index = 1;
    bool afterFlags = false;
    while (index < arguments.size()) {
        const std::string& argument = arguments[index++];
        if (afterFlags) {
            positional.push_back(argument);
        } else if (argument == "--") {
            afterFlags = true;
        } else if (argument == "--emit-source") {
            emitSource = true;
        } else if (argument == "--import-path") {
            std::optional<std::string> folder = optionValue(arguments, index++);
            if (!folder) failUsage("--import-path needs a folder");
            importPaths.push_back(*folder);
        } else if (valueFlag(argument)) {
            if (flags.count(argument)) failUsage("duplicate option '" + argument + "'");
            std::optional<std::string> value = optionValue(arguments, index++);
            if (!value) failUsage(argument + " needs a value");
            flags[argument] = *value;
        } else if (startsWith(argument, "-")) {
            failUsage("unknown GPU option '" + argument + "'");
        } else {
            positional.push_back(argument);
        }
    }
    if (positional.size() != 1) failUsage(usage);
    std::string path = normalizePath(positional[0]);
    if (!endsWith(path, ".az") && !endsWith(path, ".azgpu")) failUsage("GPU compilation expects an Azora source file");
    std::string extension = gpuExtension(*target);
    std::string profile = flags.count("--profile") ? flags["--profile"] : gpuDefaultProfile(*target);
    bool valid = false;
    switch (*target) {
        case GpuTarget::VULKAN: valid = vulkanProfile(profile); break;
        case GpuTarget::DIRECTX: valid = shaderModel(profile) && toIntOrNull(substringBefore(profile, "."), 10).value_or(0) >= 6; break;
        case GpuTarget::METAL: valid = metalSdk(profile); break;
    }
    if (!valid) failUsage("invalid " + extension + " profile '" + profile + "'");
    std::optional<std::string> standard;
    if (flags.count("--metal-standard")) standard = flags["--metal-standard"];
    if (standard && (*target != GpuTarget::METAL || !metalStandard(*standard))) {
        failUsage("--metal-standard requires a Metal target and a version such as metal3.2");
    }
    if (emitSource && flags.count("-o")) failUsage("--emit-source writes to standard output");
    std::optional<std::string> entry;
    if (flags.count("--entry")) entry = flags["--entry"];
    std::string output;
    if (flags.count("-o")) {
        output = normalizePath(flags["-o"]);
    } else {
        output = stem(path);
        if (entry) output += "." + *entry;
        output += "." + extension;
    }
    if (!endsWith(output, "." + extension) && !endsWith(output, "/") && !isDirectoryEntry(output)) {
        failUsage("output path must end in ." + extension + " or name a folder");
    }
    Options options;
    options.target = *target;
    options.path = path;
    options.entry = entry;
    options.profile = profile;
    options.output = output;
    options.emitSource = emitSource;
    options.metalStandard = standard;
    options.explicitOutput = flags.count("-o") != 0;
    options.importPaths = importPaths;
    return options;
}

const char* sourceExtension(GpuTarget target) {
    switch (target) {
        case GpuTarget::METAL: return "metal";
        case GpuTarget::VULKAN: return "glsl";
        case GpuTarget::DIRECTX: return "hlsl";
    }
    AZORA_UNREACHABLE();
}

// DXC ships no macOS build: the Azora toolchain folder may hold one (run through an emulator).
std::string dxc() {
    if (std::optional<std::string> configured = envVar("AZORA_DXC")) return *configured;
    if (std::optional<std::string> home = envVar("HOME")) {
        std::string bundled = *home + "/.azora/toolchains/dxc/dxc";
        if (pathExists(bundled)) return bundled;
    }
    return "dxc";
}

std::vector<std::string> toolCommand(const Options& options, const GpuShaderSource& shader, const std::string& source, const std::string& output) {
    switch (options.target) {
        case GpuTarget::METAL: {
            std::vector<std::string> command = {envVar("AZORA_XCRUN").value_or("xcrun"), "-sdk", options.profile, "metal"};
            if (options.metalStandard) command.push_back("-std=" + *options.metalStandard);
            // Shared modules declare constants and samplers an entry point may not use.
            for (const char* part : {"-Wno-unused-const-variable", "-Wno-unused-variable", "-o"}) command.push_back(part);
            command.push_back(output);
            command.push_back(source);
            return command;
        }
        case GpuTarget::VULKAN:
            return {envVar("AZORA_GLSLANG").value_or("glslangValidator"),
                    "--quiet",
                    "--target-env",
                    options.profile,
                    "--spirv-val",
                    "-S",
                    gpuGlslStage(shader.stage),
                    "--source-entrypoint",
                    "main",
                    "-e",
                    shader.backendEntry,
                    "-o",
                    output,
                    source};
        case GpuTarget::DIRECTX:
            return {dxc(),
                    "-HV",
                    "2021",
                    "-Ges",
                    "-T",
                    std::string(gpuShaderModelPrefix(shader.stage)) + "_" + replaceAll(options.profile, ".", "_"),
                    "-E",
                    shader.backendEntry,
                    "-Fo",
                    output,
                    source};
    }
    AZORA_UNREACHABLE();
}

bool hasSignature(const std::string& bytes, const std::string& signature, int64_t offset = 0) {
    if ((int64_t)bytes.size() - offset <= (int64_t)signature.size()) return false;
    for (size_t i = 0; i < signature.size(); i++) {
        if (bytes[(size_t)offset + i] != signature[i]) return false;
    }
    return true;
}

/** The little-endian 32-bit word at [offset], read as a signed number. */
int32_t wordAt(const std::string& bytes, int64_t offset) {
    uint32_t word = 0;
    for (int index = 0; index < 4; index++) word |= (uint32_t)(uint8_t)bytes[(size_t)offset + index] << (index * 8);
    return (int32_t)word;
}

bool hasDxilPart(const std::string& bytes) {
    // DXContainer header, followed by its table of offsets to four-CC parts.
    int64_t size = (int64_t)bytes.size();
    if (size < 32 || !hasSignature(bytes, "DXBC") || wordAt(bytes, 24) != size) return false;
    int64_t count = wordAt(bytes, 28);
    if (count < 1 || count > (size - 32) / 4) return false;
    int64_t endOfTable = 32 + count * 4;
    for (int64_t index = 0; index < count; index++) {
        int64_t offset = wordAt(bytes, 32 + index * 4);
        if (offset < endOfTable || offset > size - 8 || !hasSignature(bytes, "DXIL", offset)) continue;
        int64_t length = wordAt(bytes, offset + 4);
        if (length >= 1 && length <= size - offset - 8) return true;
    }
    return false;
}

bool validArtifact(GpuTarget target, const std::string& bytes) {
    switch (target) {
        case GpuTarget::METAL: return hasSignature(bytes, "MTLB");
        case GpuTarget::VULKAN: return bytes.size() >= 20 && bytes.size() % 4 == 0 && wordAt(bytes, 0) == 0x07230203;
        case GpuTarget::DIRECTX: return hasDxilPart(bytes);
    }
    AZORA_UNREACHABLE();
}

void build(const Options& options, const GpuShaderSource& shader, const std::string& output,
           const std::function<int(const std::vector<std::string>&)>& run) {
    std::optional<std::string> directory = createTemporaryDirectory("azora-gpu-");
    if (!directory) failGpu("cannot create GPU compilation directory");
    std::string extension = gpuExtension(options.target);
    try {
        std::string sourcePath = *directory + "/shader." + sourceExtension(options.target);
        std::string artifact = *directory + "/shader." + extension;
        if (std::optional<std::string> error = replaceFile(sourcePath, shader.text)) failGpu("cannot prepare shader source (" + *error + ")");
        std::vector<std::string> command = toolCommand(options, shader, sourcePath, artifact);
        int exit = 0;
        try {
            exit = run(command);
        } catch (const CompileFailure& failure) {
            failGpu("cannot start '" + command.front() + "': " + failure.message);
        }
        if (exit != 0) {
            failGpu(options.path + ": " + extension + " toolchain failed for '" + shader.entry + "' (exit " + std::to_string(exit) + ")");
        }
        std::optional<std::string> bytes = readFile(artifact);
        if (!bytes || !validArtifact(options.target, *bytes)) {
            failGpu(options.path + ": toolchain did not produce a " + extension + " shader binary");
        }
        if (std::optional<std::string> error = replaceFile(output, *bytes)) failGpu("cannot write '" + output + "' (" + *error + ")");
    } catch (...) {
        removeAll(*directory);
        throw;
    }
    removeAll(*directory);
}

}  // namespace

bool handlesCompile(const std::vector<std::string>& arguments) {
    if (!arguments.empty() && gpuTargetFromArgument(arguments[0])) return true;
    for (size_t i = 1; i < arguments.size(); i++) {
        if (isGpuFile(arguments[i])) return true;
    }
    return false;
}

bool handlesCheck(const std::vector<std::string>& arguments) {
    for (const std::string& argument : arguments) {
        if (isGpuFile(argument)) return true;
    }
    return false;
}

void check(const std::vector<std::string>& arguments) {
    std::vector<std::string> importPaths;
    std::vector<std::string> files;
    size_t index = 0;
    while (index < arguments.size()) {
        const std::string& argument = arguments[index++];
        if (argument == "--import-path") {
            if (index >= arguments.size()) failUsage("--import-path needs a folder");
            importPaths.push_back(arguments[index++]);
        } else {
            files.push_back(argument);
        }
    }
    if (files.size() != 1) failUsage("azora check <file.az> [--import-path <folder>]...");
    const std::string& path = files[0];
    GpuCompiler::check(read(path), path, importPaths);
}

void compile(const std::vector<std::string>& arguments, const std::function<int(const std::vector<std::string>&)>& run) {
    Options options = parse(arguments);
    std::string source = read(options.path);
    std::vector<GpuShaderSource> shaders;
    if (options.entry) shaders.push_back(GpuCompiler::compile(source, options.path, options.target, options.entry, options.importPaths));
    else shaders = GpuCompiler::compileAll(source, options.path, options.target, options.importPaths);
    if (options.emitSource) {
        for (const GpuShaderSource& shader : shaders) std::fwrite(shader.text.data(), 1, shader.text.size(), stdout);
        return;
    }
    bool several = shaders.size() > 1;
    std::string extension = gpuExtension(options.target);
    // `-o folder/` (or an existing folder): every module is written there under its own name.
    bool folder = options.explicitOutput && (endsWith(options.output, "/") || isDirectoryEntry(options.output));
    if (several && options.explicitOutput && !folder) {
        failUsage("-o names one file: " + options.path + " has " + std::to_string(shaders.size()) +
                  " entry points, choose one with --entry or give -o a folder");
    }
    std::string baseName = stem(substringAfterLast(options.path, "/"));
    for (const GpuShaderSource& shader : shaders) {
        std::string name = several ? baseName + "." + shader.entry + "." + extension : baseName + "." + extension;
        std::string output;
        if (folder) {
            std::string directory = options.output;
            while (!directory.empty() && directory.back() == '/') directory.pop_back();
            output = directory + "/" + name;
        } else if (several) {
            output = stem(options.path) + "." + shader.entry + "." + extension;
        } else {
            output = options.output;
        }
        build(options, shader, output, run);
    }
}

}  // namespace GpuCommand
}  // namespace azora
