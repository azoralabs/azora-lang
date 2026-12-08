// `azora.lock` (PACKAGES_DIP §4): every package a project resolved to, with the
// exact commit of each git one, so a second build - on this machine or a clean
// one - compiles the same sources. Written by `azora build`, `add` and `remove`;
// never edited by hand.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace azora {

struct Lockfile {
    /**
     * One package. A `path` package records its directory relative to the
     * project; a `git` one its repository, what the manifest asked for
     * (`reference`), the commit that answered (`rev`) and where the package
     * sits in the repository (`path`, empty for its root).
     */
    struct Locked {
        std::string name;
        std::string version;
        std::string source;
        std::string path;
        std::optional<std::string> url;
        std::optional<std::string> reference;
        std::optional<std::string> rev;
        bool operator==(const Locked&) const = default;
    };

    std::vector<Locked> packages;

    std::string render() const;
    /** The entry named [name], or null. */
    const Locked* find(const std::string& name) const;

    static constexpr const char* FILE = "azora.lock";

    /** Reads [source]. Throws PackageError. */
    static Lockfile parse(const std::string& file, const std::string& source);
};

}  // namespace azora
