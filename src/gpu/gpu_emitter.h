// Renders a GpuProgram in one shader dialect.
//
// Bindings: Metal uses `[[buffer(n)]]`, `[[texture(n)]]` and `[[sampler(n)]]` as
// written. SPIR-V puts buffers (uniform and storage) in descriptor set 0,
// textures in set 1, samplers in set 2 and top-level `fin` samplers in set 3
// (binding = declaration order). DXIL uses `b`/`t`/`u` registers in space 0 for
// buffers, `t`/`u` in space 1 for textures, `s` in space 0 for samplers and
// space 3 for top-level samplers.
#pragma once

#include "gpu/gpu_program.h"

#include <map>
#include <set>
#include <utility>

namespace azora {

/**
 * A value while a body is rendered: its type, its spelling in the target, whether
 * it may be assigned, and - for buffers, uniform blocks, textures, samplers and
 * workgroup arrays - which resource it is ([type] is then the element, block,
 * texture or array type).
 */
struct GpuValue {
    GpuType type;
    std::string code;
    bool writable = false;
    std::optional<GpuResource> resource;
};

struct GpuEmitter {
    GpuEmitter(const GpuProgram& program, GpuTarget target) : program(program), target(target) {}

    const GpuProgram& program;
    GpuTarget target;
    /** The top-level constants and samplers by name, as bodies read them. */
    OrderedMap<std::string, GpuValue> constants;

    GpuShaderSource emit(const std::vector<const GpuFunction*>& entries);
    /** Type-checks every declaration of the program, used or not. */
    void check();

    /**
     * The symbol of [function] rendered with [resources] bound to its resource
     * parameters (SPIR-V and DXIL only; Metal passes resources as arguments, so
     * it renders each function once).
     */
    std::string instance(const GpuFunction& function, const std::vector<std::optional<GpuValue>>& resources);

    std::string type(const GpuType& type) const;
    /** `float name[4]` for arrays, `float3 name` otherwise. */
    std::string declaration(const GpuType& type, const std::string& name) const;
    std::string arrayLiteral(const GpuType& type, const std::vector<std::string>& elements) const;
    std::string constructor(const GpuType& type, const std::vector<std::string>& arguments) const;
    std::string field(const std::string& name) const;
    std::string caseConstructor(const GpuAggregate& aggregate, const GpuCase& c, const std::vector<std::string>& args) const;
    std::string zero(const GpuType& type) const;
    std::string parameter(size_t index) const;
    /** A function's signature; Metal lists resources as reference parameters, SPIR-V and DXIL leave them out. */
    std::string signature(const GpuFunction& function, const std::string& symbol) const;
    /** Emits a helper once (fmod for SPIR-V) and answers its name. */
    std::string helper(const std::string& name, const GpuType& type);
    /** DXIL answers a texture's size through out parameters: one small function per texture type. */
    std::string sizeHelper(const GpuType& type);

private:
    using InstanceKey = std::pair<const GpuFunction*, std::vector<std::optional<std::string>>>;
    std::map<InstanceKey, std::string> instances;
    std::set<InstanceKey> active;
    std::vector<std::string> bodies;
    std::map<const GpuFunction*, int> variants;
    OrderedMap<std::string, std::string> helpers;
    std::string constantSource;

    std::vector<const GpuAggregate*> aggregateOrder() const;
    std::string textureType(const GpuType& type, const std::optional<std::string>& format) const;
    std::string metalResource(const GpuParameter& parameter, GpuResource resource) const;
    std::string appendAggregate(const GpuAggregate& aggregate) const;
    std::string emitConstants();
    std::string appendSamplers() const;
    /** Declares entry resource [parameter] in [out] as a SPIR-V / DXIL global and answers the value code reaches it through. */
    GpuValue global(std::string& out, const GpuParameter& parameter, size_t index) const;
    void appendEntry(std::string& out, const GpuFunction& entry, const std::string& symbol, bool multiple) const;
    std::string metalVarying(const GpuPort& port, const GpuType& type) const;
};

}  // namespace azora
