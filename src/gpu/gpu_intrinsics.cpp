// The GPU built-in functions (see gpu_intrinsics.h).
#include "gpu/gpu_intrinsics.h"

namespace azora {

namespace {

GpuIntrinsic builtin(const std::string& name, int arity, GpuResultShape result = GpuResultShape::SAME, bool integers = false,
                     const char* metal = nullptr, const char* glsl = nullptr, const char* hlsl = nullptr) {
    return GpuIntrinsic{name, arity, result, integers, metal ? metal : name, glsl ? glsl : name, hlsl ? hlsl : name};
}

}  // namespace

const OrderedMap<std::string, GpuIntrinsic>& gpuIntrinsics() {
    static const OrderedMap<std::string, GpuIntrinsic> intrinsics = [] {
        using S = GpuResultShape;
        OrderedMap<std::string, GpuIntrinsic> m;
        for (const GpuIntrinsic& i : {
                 builtin("abs", 1, S::SAME, true),
                 builtin("sign", 1),
                 builtin("floor", 1),
                 builtin("ceil", 1),
                 builtin("fract", 1, S::SAME, false, nullptr, nullptr, "frac"),
                 builtin("round", 1),
                 builtin("trunc", 1),
                 builtin("sqrt", 1),
                 builtin("rsqrt", 1, S::SAME, false, nullptr, "inversesqrt"),
                 builtin("exp", 1),
                 builtin("exp2", 1),
                 builtin("log", 1),
                 builtin("log2", 1),
                 builtin("sin", 1),
                 builtin("cos", 1),
                 builtin("tan", 1),
                 builtin("asin", 1),
                 builtin("acos", 1),
                 builtin("atan", 1),
                 builtin("sinh", 1),
                 builtin("cosh", 1),
                 builtin("tanh", 1),
                 builtin("saturate", 1, S::SAME, false, nullptr, ""),
                 builtin("normalize", 1),
                 builtin("length", 1, S::SCALAR),
                 builtin("dpdx", 1, S::SAME, false, "dfdx", "dFdx", "ddx"),
                 builtin("dpdy", 1, S::SAME, false, "dfdy", "dFdy", "ddy"),
                 builtin("fwidth", 1),
                 builtin("isNan", 1, S::BOOL, false, "isnan", "isnan", "isnan"),
                 builtin("isInf", 1, S::BOOL, false, "isinf", "isinf", "isinf"),
                 builtin("pow", 2),
                 builtin("atan2", 2, S::SAME, false, nullptr, "atan"),
                 builtin("min", 2, S::SAME, true),
                 builtin("max", 2, S::SAME, true),
                 builtin("step", 2),
                 builtin("fmod", 2, S::SAME, false, nullptr, ""),
                 builtin("distance", 2, S::SCALAR),
                 builtin("dot", 2, S::SCALAR),
                 builtin("reflect", 2),
                 builtin("clamp", 3, S::SAME, true),
                 builtin("mix", 3, S::SAME, false, nullptr, nullptr, "lerp"),
                 builtin("smoothstep", 3),
                 builtin("fma", 3, S::SAME, false, nullptr, nullptr, "mad"),
             }) {
            m.set(i.name, i);
        }
        return m;
    }();
    return intrinsics;
}

const OrderedSet<std::string>& gpuSpecialIntrinsics() {
    static const OrderedSet<std::string> names = {
        "cross", "refract", "select", "any", "all", "transpose", "determinant",
        "asFloat", "asInt", "asUInt", "countBits", "reverseBits",
        "discardFragment", "workgroupBarrier", "storageBarrier",
        "atomicAdd", "atomicMin", "atomicMax", "atomicAnd", "atomicOr", "atomicXor", "atomicExchange",
        "atomicLoad", "atomicStore",
    };
    return names;
}

const OrderedSet<std::string>& gpuIntrinsicNames() {
    static const OrderedSet<std::string> names = [] {
        OrderedSet<std::string> all;
        for (const auto& [name, _] : gpuIntrinsics()) all.add(name);
        for (const std::string& name : gpuSpecialIntrinsics()) all.add(name);
        return all;
    }();
    return names;
}

const OrderedSet<std::string>& gpuTextureMethods() {
    static const OrderedSet<std::string> names = {
        "sample", "sampleLevel", "sampleBias", "sampleGrad", "sampleCompare", "gather", "read", "write",
        "size", "width", "height", "depth",
    };
    return names;
}

}  // namespace azora
