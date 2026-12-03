// The stable surface of the standard library (STABILITY_DIP §2): every
// declaration visible outside its module and not `@Experimental`, with its
// signature.
//
// The listing is checked into the repository (std/STABLE_SURFACE.txt) and
// compared with what the sources declare, so a change to what 0.1 promises is
// a change to that file in review. It is read from the sources as parsed, with
// no analysis: what is promised is what is written.
#pragma once

#include "frontend/ast.h"
#include "stdlib/stdlib_source.h"

#include <string>
#include <vector>

namespace azora {

namespace StdSurface {

extern const char* const HEADER;

struct Survey {
    std::string listing;
    /**
     * Stable declarations whose signatures name an experimental type: a promise
     * that cannot be kept, since the type it hands out may change. Each is
     * `module: line - names experimental 'Type'`.
     */
    std::vector<std::string> contradictions;
};

/** The surface of [sources], whose paths are below `std/`. */
Survey survey(std::vector<StdlibFile> sources);

/** A type as it is written. */
std::string type(const TypeRef& ref);

/**
 * A default value, a `where` clause or a decorator argument, as written - for
 * the forms such places hold. Anything else is shown as `…`: that a default
 * exists is part of the surface even where its value is not shown.
 */
std::string expr(const Expr& expr);

}  // namespace StdSurface

}  // namespace azora
