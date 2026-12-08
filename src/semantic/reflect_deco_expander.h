// Expands
// `inline for X in reflect<*>.withAnnot<D> { body }` at compile time, once per
// declaration carrying decorator D, folding the `reflect<X>` queries
// (`declName`, `hasAnnot<D>`, `annotMeta<D>.field`, `params`) against it.
//
#pragma once

#include "base/ordered.h"
#include "frontend/ast.h"

#include <string>

namespace azora {
namespace ReflectDecoExpander {

/**
 * The functions of [program] whose code depends on what the whole program
 * declares: each that unrolls a `reflect<*>.withAnnot<D>` loop, and each that
 * calls an `inline` one that does (whose body it takes in). Read before
 * expand(), by the names they are lowered under (top-level functions by name,
 * members as memberSymbol spells them).
 *
 * A package interface compiles its functions without the program that will
 * use them, so it leaves these to that program: the declarations they
 * enumerate are only all known there.
 */
OrderedSet<std::string> enumerating(const Program& program);

Program expand(Arena& arena, const Program& program);

}  // namespace ReflectDecoExpander
}  // namespace azora
