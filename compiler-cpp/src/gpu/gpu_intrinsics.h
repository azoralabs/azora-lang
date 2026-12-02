// The GPU built-in functions: the component-wise ones with their spelling in
// each dialect, the ones with typing rules of their own, and texture methods.
#pragma once

#include "base/ordered.h"

#include <string>

namespace azora {

/** What a built-in function answers, given the type T its arguments agree on. */
enum class GpuResultShape {
    /** T itself. */
    SAME,
    /** T's scalar (length, dot, distance). */
    SCALAR,
    /** A Bool vector as wide as T (isNan, isInf). */
    BOOL,
};

/**
 * A component-wise built-in: [arity] arguments of one numeric type T (a scalar
 * argument is spread over T's width), Float components only unless [integers].
 * Spellings per target; "" is handled specially by GpuBody.
 */
struct GpuIntrinsic {
    std::string name;
    int arity = 1;
    GpuResultShape result = GpuResultShape::SAME;
    bool integers = false;
    std::string metal;
    std::string glsl;
    std::string hlsl;
};

/** The component-wise built-ins by name, in declaration order. */
const OrderedMap<std::string, GpuIntrinsic>& gpuIntrinsics();

/** Built-ins with their own typing rules (vectors of Bool, matrices, bits, atomics, statements). */
const OrderedSet<std::string>& gpuSpecialIntrinsics();

/** Every built-in function name. */
const OrderedSet<std::string>& gpuIntrinsicNames();

/** Texture methods: `texture.sample(sampler, uv)` and the rest. */
const OrderedSet<std::string>& gpuTextureMethods();

}  // namespace azora
