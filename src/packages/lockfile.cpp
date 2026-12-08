// See lockfile.h.
#include "packages/lockfile.h"

#include "base/text.h"
#include "packages/azon.h"
#include "packages/manifest.h"

#include <algorithm>

namespace azora {

std::string Lockfile::render() const {
    std::vector<Locked> sorted = packages;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Locked& a, const Locked& b) { return compareUtf16(a.name, b.name) < 0; });
    std::string out = "// azora.lock - written by azora build, add and remove; do not edit.\nversion: 1\npackages: [\n";
    for (const Locked& p : sorted) {
        out += "    { name: " + Azon::quote(p.name) + " version: " + Azon::quote(p.version) + " source: " + Azon::quote(p.source) +
               " path: " + Azon::quote(p.path);
        if (p.url) out += " url: " + Azon::quote(*p.url);
        if (p.reference) out += " reference: " + Azon::quote(*p.reference);
        if (p.rev) out += " rev: " + Azon::quote(*p.rev);
        out += " }\n";
    }
    return out + "]\n";
}

const Lockfile::Locked* Lockfile::find(const std::string& name) const {
    for (const Locked& locked : packages) {
        if (locked.name == name) return &locked;
    }
    return nullptr;
}

Lockfile Lockfile::parse(const std::string& file, const std::string& source) {
    AzonValue doc;
    try {
        doc = Azon::parse(source);
    } catch (const AzonError& error) {
        throw PackageError{file + ": " + error.message};
    }
    const AzonValue* version = doc.get("version");
    std::optional<std::string> number = version && version->kind == AzonValue::Kind::Num ? std::optional<std::string>(version->content) : std::nullopt;
    if (number != "1") throw PackageError{file + ": lockfile version " + number.value_or("missing") + " is not one this azora reads (1)"};
    Lockfile lock;
    const AzonValue* entries = doc.get("packages");
    if (!entries || entries->kind != AzonValue::Kind::Arr) return lock;
    for (const AzonValue& entry : entries->elements) {
        if (!entry.isObject()) throw PackageError{file + ": a package entry is not an object"};
        std::optional<std::string> name = textAt(entry, "name");
        if (!name) throw PackageError{file + ": a package entry has no name"};
        std::optional<std::string> from = textAt(entry, "source");
        if (!from) throw PackageError{file + ": '" + *name + "' has no source"};
        lock.packages.push_back(Locked{*name, textAt(entry, "version").value_or("0.0.0"), *from, textAt(entry, "path").value_or(""),
                                       textAt(entry, "url"), textAt(entry, "reference"), textAt(entry, "rev")});
    }
    return lock;
}

}  // namespace azora
