// Rendering a GPU program in one shader dialect (see gpu_emitter.h).
#include "gpu/gpu_emitter.h"

#include "base/failure.h"
#include "base/text.h"
#include "gpu/gpu_body.h"

#include <functional>

namespace azora {

namespace {

std::string joined(const std::vector<std::string>& parts) { return join(parts, ", "); }

void appendLine(std::string& out, const std::string& text) {
    out += text;
    out += '\n';
}

bool isInteger(const GpuType& type) {
    return type.is(GpuType::Kind::Numeric) && (type.scalar == GpuScalar::INT || type.scalar == GpuScalar::UINT);
}

/** `LessEqual` as `less_equal`: an underscore between a lower-case and an upper-case ASCII letter, then lower case. */
std::string snake(const std::string& name) {
    std::string out;
    for (size_t i = 0; i < name.size(); i++) {
        char c = name[i];
        if (i + 1 < name.size() && c >= 'a' && c <= 'z' && name[i + 1] >= 'A' && name[i + 1] <= 'Z') {
            out += c;
            out += '_';
            out += name[i + 1];
            i++;
        } else {
            out += c;
        }
    }
    return lowercase(out);
}

}  // namespace

GpuShaderSource GpuEmitter::emit(const std::vector<const GpuFunction*>& entries) {
    constantSource = emitConstants();
    std::string wrappers;
    std::string globals;
    for (const GpuFunction* entry : entries) {
        std::vector<std::optional<GpuValue>> bound;
        for (size_t index = 0; index < entry->parameters.size(); index++) {
            const GpuParameter& parameter = entry->parameters[index];
            if (target == GpuTarget::METAL || !parameter.resource()) bound.push_back(std::nullopt);
            else bound.push_back(global(globals, parameter, index));
        }
        std::string symbol = instance(*entry, bound);
        appendEntry(wrappers, *entry, symbol, entries.size() > 1);
    }
    const GpuFunction* single = entries.size() == 1 ? entries[0] : nullptr;
    std::string source;
    switch (target) {
        case GpuTarget::METAL: appendLine(source, "#include <metal_stdlib>\nusing namespace metal;"); break;
        case GpuTarget::VULKAN: appendLine(source, "#version 450\n#extension GL_EXT_samplerless_texture_functions : require"); break;
        case GpuTarget::DIRECTX: appendLine(source, "#pragma pack_matrix(row_major)"); break;
    }
    for (const GpuAggregate* aggregate : aggregateOrder()) {
        if (!aggregate->plainEnum()) source += appendAggregate(*aggregate);
    }
    source += constantSource;
    source += appendSamplers();
    source += globals;
    for (const auto& [_, helperText] : helpers) source += helperText;
    for (const std::string& body : bodies) source += body;
    source += wrappers;
    const GpuFunction& first = *entries.front();
    GpuShaderSource shader;
    shader.text = std::move(source);
    shader.entry = first.decl.name;
    shader.stage = *first.stage;
    if (single == nullptr) shader.backendEntry = first.decl.name;
    else if (target == GpuTarget::DIRECTX) shader.backendEntry = "az_entry";
    else shader.backendEntry = single->decl.name;
    for (const GpuFunction* entry : entries) shader.entries.push_back(entry->decl.name);
    return shader;
}

void GpuEmitter::check() {
    aggregateOrder();
    constantSource = emitConstants();
    for (const auto& [_, function] : program.functions) instance(*function, {});
}

std::vector<const GpuAggregate*> GpuEmitter::aggregateOrder() const {
    std::set<const GpuAggregate*> activeNodes;
    std::set<const GpuAggregate*> visited;
    std::vector<const GpuAggregate*> order;
    std::function<void(const GpuAggregate*)> visit = [&](const GpuAggregate* node) {
        if (visited.count(node)) return;
        if (!activeNodes.insert(node).second) node->site.fail("recursive GPU type '" + node->name + "' has no finite layout");
        std::vector<const GpuAggregate*> edges;
        for (const GpuType& dependency : node->dependencies()) {
            const GpuType* named = nullptr;
            if (dependency.is(GpuType::Kind::Named)) named = &dependency;
            else if (dependency.is(GpuType::Kind::FixedArray) && dependency.element->is(GpuType::Kind::Named)) named = dependency.element.get();
            if (named) edges.push_back(&program.aggregate(named->name));
        }
        for (const GpuAggregate* edge : edges) visit(edge);
        activeNodes.erase(node);
        visited.insert(node);
        order.push_back(node);
    };
    for (const auto& [_, aggregate] : program.aggregates) visit(aggregate.get());
    return order;
}

std::string GpuEmitter::instance(const GpuFunction& function, const std::vector<std::optional<GpuValue>>& resources) {
    std::vector<std::optional<std::string>> codes;
    if (target != GpuTarget::METAL) {
        for (const std::optional<GpuValue>& resource : resources) {
            codes.push_back(resource ? std::optional<std::string>(resource->code) : std::nullopt);
        }
    }
    InstanceKey key{&function, codes};
    if (auto found = instances.find(key); found != instances.end()) return found->second;
    if (active.count(key)) function.site().fail("recursive GPU function '" + function.displayName() + "'");
    active.insert(key);
    int variant = variants[&function];
    variants[&function] = variant + 1;
    std::string symbol = variant == 0 ? function.symbol() : function.symbol() + "_v" + std::to_string(variant);
    std::string body = GpuBody(*this, &function, function.file, resources, symbol).emit();
    active.erase(key);
    instances[key] = symbol;
    bodies.push_back(std::move(body));
    return symbol;
}

// ── Types and values ──

std::string GpuEmitter::type(const GpuType& t) const {
    switch (t.kind) {
        case GpuType::Kind::Named: return program.aggregate(t.name).plainEnum() ? "uint" : "az_t_" + gpuName(t.name);
        case GpuType::Kind::Numeric: {
            if (t.width == 1) return gpuShaderName(t.scalar);
            if (target == GpuTarget::VULKAN) {
                std::string prefix;
                switch (t.scalar) {
                    case GpuScalar::FLOAT: prefix = "vec"; break;
                    case GpuScalar::INT: prefix = "ivec"; break;
                    case GpuScalar::UINT: prefix = "uvec"; break;
                    case GpuScalar::BOOL: prefix = "bvec"; break;
                    default: fail("invalid vector type");
                }
                return prefix + std::to_string(t.width);
            }
            return gpuShaderName(t.scalar) + std::to_string(t.width);
        }
        case GpuType::Kind::Matrix:
            if (target == GpuTarget::VULKAN) return "mat" + std::to_string(t.size);
            return "float" + std::to_string(t.size) + "x" + std::to_string(t.size);
        case GpuType::Kind::FixedArray: return type(*t.element);
        case GpuType::Kind::Atomic:
            if (target == GpuTarget::METAL) return std::string("atomic_") + gpuShaderName(t.scalar);
            return gpuShaderName(t.scalar);
        case GpuType::Kind::Texture: return textureType(t, std::nullopt);
        case GpuType::Kind::Sampler:
            switch (target) {
                case GpuTarget::METAL: return "sampler";
                case GpuTarget::VULKAN: return t.comparison ? "samplerShadow" : "sampler";
                case GpuTarget::DIRECTX: return t.comparison ? "SamplerComparisonState" : "SamplerState";
            }
    }
    AZORA_UNREACHABLE();
}

std::string GpuEmitter::textureType(const GpuType& t, const std::optional<std::string>& format) const {
    switch (target) {
        case GpuTarget::METAL: {
            std::string base = t.depth() ? replaceAll(gpuShapeMetal(t.shape), "texture", "depth") : gpuShapeMetal(t.shape);
            switch (t.access) {
                case GpuTextureAccess::WRITE: return base + "<float, access::write>";
                case GpuTextureAccess::READ_WRITE: return base + "<float, access::read_write>";
                default: return base + "<float>";
            }
        }
        case GpuTarget::VULKAN: {
            std::string spelled;
            switch (t.access) {
                case GpuTextureAccess::WRITE: spelled = std::string("writeonly image") + gpuShapeGlsl(t.shape); break;
                case GpuTextureAccess::READ_WRITE: spelled = std::string("image") + gpuShapeGlsl(t.shape); break;
                default: spelled = std::string("texture") + gpuShapeGlsl(t.shape); break;
            }
            if (format && t.writable()) {
                spelled = replaceAll("layout(" + *format + ") " + spelled, "layout(" + *format + ") writeonly", "writeonly");
            }
            return spelled;
        }
        case GpuTarget::DIRECTX: {
            std::string texel = t.depth() ? "float" : "float4";
            return std::string(t.writable() ? "RW" : "") + gpuShapeHlsl(t.shape) + "<" + texel + ">";
        }
    }
    AZORA_UNREACHABLE();
}

std::string GpuEmitter::declaration(const GpuType& t, const std::string& name) const {
    if (t.is(GpuType::Kind::FixedArray)) return type(*t.element) + " " + name + "[" + std::to_string(t.size) + "]";
    return type(t) + " " + name;
}

std::string GpuEmitter::arrayLiteral(const GpuType& t, const std::vector<std::string>& elements) const {
    if (target == GpuTarget::VULKAN) return type(*t.element) + "[" + std::to_string(t.size) + "](" + joined(elements) + ")";
    return "{" + joined(elements) + "}";
}

std::string GpuEmitter::constructor(const GpuType& t, const std::vector<std::string>& arguments) const {
    std::string name = t.is(GpuType::Kind::Named) ? "az_make_" + gpuName(t.name) : type(t);
    return name + "(" + joined(arguments) + ")";
}

std::string GpuEmitter::field(const std::string& name) const { return "az_field_" + gpuName(name); }

std::string GpuEmitter::caseConstructor(const GpuAggregate& aggregate, const GpuCase& c, const std::vector<std::string>& args) const {
    if (!aggregate.tagged) return std::to_string(c.index) + "u";
    return "az_case_" + gpuName(aggregate.name) + "_" + std::to_string(c.index) + "(" + joined(args) + ")";
}

std::string GpuEmitter::zero(const GpuType& t) const {
    switch (t.kind) {
        case GpuType::Kind::Named: {
            const GpuAggregate& aggregate = program.aggregate(t.name);
            if (aggregate.tagged) {
                const GpuCase& first = aggregate.cases.front();
                std::vector<std::string> payload;
                for (const GpuType& type : first.payload) payload.push_back(zero(type));
                return caseConstructor(aggregate, first, payload);
            }
            if (aggregate.plainEnum()) return "0u";
            std::vector<std::string> fields;
            for (const GpuField& f : aggregate.fields) fields.push_back(zero(f.type));
            return constructor(t, fields);
        }
        case GpuType::Kind::Numeric: {
            std::string scalar;
            switch (t.scalar) {
                case GpuScalar::FLOAT: scalar = "0.0f"; break;
                case GpuScalar::UINT: scalar = "0u"; break;
                case GpuScalar::INT: scalar = "0"; break;
                case GpuScalar::BOOL: scalar = "false"; break;
                case GpuScalar::UNIT: fail("cannot zero Unit");
            }
            if (t.width == 1) return scalar;
            return constructor(t, std::vector<std::string>((size_t)t.width, scalar));
        }
        case GpuType::Kind::Matrix: {
            std::vector<std::string> columns;
            for (int32_t i = 0; i < t.size; i++) columns.push_back(zero(t.column()));
            return constructor(t, columns);
        }
        case GpuType::Kind::FixedArray: {
            std::vector<std::string> elements;
            for (int32_t i = 0; i < t.size; i++) elements.push_back(zero(*t.element));
            return arrayLiteral(t, elements);
        }
        default: fail("cannot zero " + t.text());
    }
}

std::string GpuEmitter::parameter(size_t index) const { return "az_p_" + std::to_string(index); }

std::string GpuEmitter::signature(const GpuFunction& function, const std::string& symbol) const {
    std::vector<std::string> parameters;
    if (function.receiver()) {
        std::string receiverType = type(function.owner->type());
        if (!function.mutableReceiver()) parameters.push_back(receiverType + " az_self");
        else if (target == GpuTarget::METAL) parameters.push_back("thread " + receiverType + "& az_self");
        else parameters.push_back("inout " + receiverType + " az_self");
    }
    for (size_t index = 0; index < function.parameters.size(); index++) {
        const GpuParameter& p = function.parameters[index];
        std::optional<GpuResource> resource = p.resource();
        if (!resource) parameters.push_back(declaration(p.type, parameter(index)));
        else if (target == GpuTarget::METAL) parameters.push_back(metalResource(p, *resource) + " " + parameter(index));
    }
    return type(function.result) + " " + symbol + "(" + joined(parameters) + ")";
}

std::string GpuEmitter::metalResource(const GpuParameter& p, GpuResource resource) const {
    switch (resource) {
        case GpuResource::STORAGE: return "device " + type(p.type) + "*";
        case GpuResource::READ_STORAGE: return "device const " + type(p.type) + "*";
        case GpuResource::CONSTANT: return "constant " + type(p.type) + "*";
        case GpuResource::UNIFORM: return "constant " + type(p.type) + "&";
        case GpuResource::TEXTURE: return textureType(p.type, std::nullopt);
        case GpuResource::SAMPLER: return "sampler";
        case GpuResource::WORKGROUP: return "threadgroup " + type(*p.type.element) + "*";
    }
    AZORA_UNREACHABLE();
}

std::string GpuEmitter::helper(const std::string& name, const GpuType& t) {
    std::string spelled = type(t);
    std::string symbol = "az_" + name + "_" + spelled;
    if (!helpers.contains(symbol)) {
        if (name != "fmod") fail("unknown helper " + name);
        helpers.set(symbol, spelled + " " + symbol + "(" + spelled + " a, " + spelled + " b) { return a - b * trunc(a / b); }\n");
    }
    return symbol;
}

std::string GpuEmitter::sizeHelper(const GpuType& t) {
    std::string spelled = textureType(t, std::nullopt);
    std::string symbol = "az_size_" + t.name;
    if (!helpers.contains(symbol)) {
        std::string text;
        switch (t.shape) {
            case GpuTextureShape::VOLUME:
                text = "uint3 " + symbol + "(" + spelled + " t) { uint w, h, d; t.GetDimensions(w, h, d); return uint3(w, h, d); }\n";
                break;
            case GpuTextureShape::LAYERS:
                text = "uint2 " + symbol + "(" + spelled + " t) { uint w, h, n; t.GetDimensions(w, h, n); return uint2(w, h); }\n";
                break;
            default: text = "uint2 " + symbol + "(" + spelled + " t) { uint w, h; t.GetDimensions(w, h); return uint2(w, h); }\n";
        }
        helpers.set(symbol, text);
    }
    return symbol;
}

// ── Declarations ──

std::string GpuEmitter::appendAggregate(const GpuAggregate& aggregate) const {
    std::vector<std::pair<std::string, GpuType>> fields;
    if (!aggregate.tagged) {
        for (const GpuField& f : aggregate.fields) fields.push_back({field(f.name), f.type});
        if (fields.empty()) fields.push_back({"az_empty", gpuUInt()});
    } else {
        fields.push_back({"az_tag", gpuUInt()});
        for (const GpuCase& c : aggregate.cases) {
            for (size_t index = 0; index < c.payload.size(); index++) fields.push_back({c.field(index), c.payload[index]});
        }
    }
    std::string out;
    std::string name = type(aggregate.type());
    appendLine(out, "struct " + name + " {");
    for (const auto& [f, t] : fields) appendLine(out, "    " + declaration(t, f) + ";");
    appendLine(out, "};");
    // Packs with arrays are read from buffers, not built in shader code.
    for (const auto& [_, t] : fields) {
        if (t.is(GpuType::Kind::FixedArray)) return out;
    }
    std::vector<std::string> signatureParts;
    for (size_t index = 0; index < fields.size(); index++) signatureParts.push_back(type(fields[index].second) + " az_a_" + std::to_string(index));
    std::string factory = "az_make_" + gpuName(aggregate.name);
    bool empty = !aggregate.tagged && aggregate.fields.empty();
    appendLine(out, name + " " + factory + "(" + (empty ? "" : joined(signatureParts)) + ") {");
    appendLine(out, "    " + name + " az_value;");
    for (size_t index = 0; index < fields.size(); index++) {
        std::string initializer = empty ? "0u" : "az_a_" + std::to_string(index);
        appendLine(out, "    az_value." + fields[index].first + " = " + initializer + ";");
    }
    appendLine(out, "    return az_value;");
    appendLine(out, "}");
    for (const GpuCase& c : aggregate.cases) {
        std::vector<std::string> payload;
        for (size_t index = 0; index < c.payload.size(); index++) payload.push_back(type(c.payload[index]) + " az_p_" + std::to_string(index));
        std::vector<std::string> args = {std::to_string(c.index) + "u"};
        for (const GpuCase& other : aggregate.cases) {
            for (size_t index = 0; index < other.payload.size(); index++) {
                args.push_back(other.index == c.index ? "az_p_" + std::to_string(index) : zero(other.payload[index]));
            }
        }
        std::string caseName = "az_case_" + gpuName(aggregate.name) + "_" + std::to_string(c.index);
        appendLine(out, name + " " + caseName + "(" + joined(payload) + ") { return " + factory + "(" + joined(args) + "); }");
    }
    return out;
}

std::string GpuEmitter::emitConstants() {
    std::string out;
    constants.clear();
    for (const auto& [name, sampler] : program.samplers) {
        constants.set(name, GpuValue{GpuType::sampler(sampler.comparison), "az_s_" + gpuName(name), false, GpuResource::SAMPLER});
    }
    for (const auto& [name, constant] : program.constants) {
        const TopLevelFinDecl& decl = constant.decl;
        GpuSite site{constant.file, decl.line};
        std::optional<GpuType> expected;
        if (decl.type) expected = program.type(decl.type, site);
        GpuValue value = GpuBody(*this, nullptr, constant.file).constant(decl.initializer, expected);
        std::string symbol = "az_c_" + gpuName(name);
        std::string qualifier;
        switch (target) {
            case GpuTarget::METAL: qualifier = "constant"; break;
            case GpuTarget::DIRECTX: qualifier = "static const"; break;
            case GpuTarget::VULKAN: qualifier = "const"; break;
        }
        appendLine(out, qualifier + " " + declaration(value.type, symbol) + " = " + value.code + ";");
        constants.set(name, GpuValue{value.type, symbol, false, std::nullopt});
    }
    return out;
}

std::string GpuEmitter::appendSamplers() const {
    std::string out;
    for (const auto& [_, sampler] : program.samplers) {
        std::string symbol = "az_s_" + gpuName(sampler.name);
        switch (target) {
            case GpuTarget::METAL: {
                std::string address;
                if (sampler.address == "Repeat") address = "repeat";
                else if (sampler.address == "ClampToEdge") address = "clamp_to_edge";
                else if (sampler.address == "MirroredRepeat") address = "mirrored_repeat";
                else address = "clamp_to_zero";
                std::vector<std::string> options = {"coord::normalized", "filter::" + lowercase(sampler.filter), "address::" + address};
                if (sampler.mip != "None") options.push_back("mip_filter::" + lowercase(sampler.mip));
                if (sampler.comparison) options.push_back("compare_func::" + snake(sampler.compare));
                appendLine(out, "constexpr sampler " + symbol + "(" + joined(options) + ");");
                break;
            }
            case GpuTarget::VULKAN:
                appendLine(out, "layout(set = 3, binding = " + std::to_string(sampler.slot) + ") uniform " +
                                    (sampler.comparison ? "samplerShadow" : "sampler") + " " + symbol + ";");
                break;
            case GpuTarget::DIRECTX:
                appendLine(out, std::string(sampler.comparison ? "SamplerComparisonState" : "SamplerState") + " " + symbol +
                                    " : register(s" + std::to_string(sampler.slot) + ", space3);");
                break;
        }
    }
    return out;
}

GpuValue GpuEmitter::global(std::string& out, const GpuParameter& p, size_t index) const {
    GpuResource resource = *p.resource();
    std::string spelled = type(p.type);
    const GpuPort& port = *p.port;
    switch (port.kind) {
        case GpuPort::Kind::Storage: {
            std::string binding = std::to_string(*port.binding);
            bool writable = port.writable;
            if (target == GpuTarget::VULKAN) {
                appendLine(out, "layout(std430, set = 0, binding = " + binding + ") " + (writable ? "" : "readonly ") + "buffer az_block_" + binding + " {");
                appendLine(out, "    " + spelled + " az_elements[];");
                appendLine(out, "} az_buffer_" + binding + ";");
                return GpuValue{p.type, "az_buffer_" + binding + ".az_elements", writable, resource};
            }
            std::string buffer = writable ? "RWStructuredBuffer" : "StructuredBuffer";
            appendLine(out, buffer + "<" + spelled + "> az_buffer_" + binding + " : register(" + (writable ? "u" : "t") + binding + ", space0);");
            return GpuValue{p.type, "az_buffer_" + binding, writable, resource};
        }
        case GpuPort::Kind::Uniform: {
            std::string binding = std::to_string(*port.binding);
            if (target == GpuTarget::DIRECTX && !p.type.is(GpuType::Kind::Named)) {
                // ConstantBuffer<T> needs a struct: a lone number or matrix is a cbuffer member.
                appendLine(out, "cbuffer az_cblock_" + binding + " : register(b" + binding + ", space0) { " + spelled + " az_uniform_" + binding + "; };");
                return GpuValue{p.type, "az_uniform_" + binding, false, resource};
            }
            if (target == GpuTarget::VULKAN) {
                appendLine(out, "layout(std140, set = 0, binding = " + binding + ") uniform az_ublock_" + binding + " { " + spelled +
                                    " az_value; } az_uniform_" + binding + ";");
                return GpuValue{p.type, "az_uniform_" + binding + ".az_value", false, resource};
            }
            appendLine(out, "ConstantBuffer<" + spelled + "> az_uniform_" + binding + " : register(b" + binding + ", space0);");
            return GpuValue{p.type, "az_uniform_" + binding, false, resource};
        }
        case GpuPort::Kind::Texture: {
            std::string binding = std::to_string(*port.binding);
            const GpuType& texture = p.type;
            if (target == GpuTarget::VULKAN) {
                std::string access = texture.access == GpuTextureAccess::WRITE ? "writeonly " : "";
                if (texture.writable()) {
                    appendLine(out, "layout(set = 1, binding = " + binding + ", " + port.format + ") uniform " + access + "image" +
                                        gpuShapeGlsl(texture.shape) + " az_texture_" + binding + ";");
                } else {
                    appendLine(out, "layout(set = 1, binding = " + binding + ") uniform texture" + gpuShapeGlsl(texture.shape) +
                                        " az_texture_" + binding + ";");
                }
            } else {
                appendLine(out, textureType(texture, std::nullopt) + " az_texture_" + binding + " : register(" + (texture.writable() ? "u" : "t") +
                                    binding + ", space1);");
            }
            return GpuValue{p.type, "az_texture_" + binding, false, resource};
        }
        case GpuPort::Kind::SamplerSlot: {
            std::string binding = std::to_string(*port.binding);
            if (target == GpuTarget::VULKAN) appendLine(out, "layout(set = 2, binding = " + binding + ") uniform " + spelled + " az_sampler_" + binding + ";");
            else appendLine(out, spelled + " az_sampler_" + binding + " : register(s" + binding + ", space0);");
            return GpuValue{p.type, "az_sampler_" + binding, false, resource};
        }
        case GpuPort::Kind::Workgroup: {
            std::string name = "az_shared_" + std::to_string(index);
            appendLine(out, std::string(target == GpuTarget::VULKAN ? "shared" : "groupshared") + " " + declaration(p.type, name) + ";");
            return GpuValue{p.type, name, true, resource};
        }
        default: fail("not a resource port");
    }
}

// ── Entry points ──

namespace {

struct Output {
    GpuType type;
    GpuPort port;
    std::optional<std::string> member;
};

struct Input {
    std::string name;
    GpuType type;
    GpuPort port;
};

}  // namespace

void GpuEmitter::appendEntry(std::string& out, const GpuFunction& entry, const std::string& symbol, bool multiple) const {
    GpuStage stage = *entry.stage;
    std::string tag = multiple ? "_" + entry.decl.name : "";
    std::string entryName = target == GpuTarget::DIRECTX ? "az_entry" : entry.decl.name;
    std::vector<Output> outputs;
    if (stage != GpuStage::COMPUTE) {
        if (entry.resultPort) {
            outputs.push_back(Output{entry.result, *entry.resultPort, std::nullopt});
        } else {
            for (const GpuField& f : program.aggregate(entry.result.name).fields) outputs.push_back(Output{f.type, *f.port, field(f.name)});
        }
    }
    // Interpolated inputs: @Location parameters and the fields of a fragment's input pack.
    std::vector<Input> inputs;
    for (size_t index = 0; index < entry.parameters.size(); index++) {
        const GpuParameter& parameter = entry.parameters[index];
        if (!parameter.port) continue;
        if (parameter.port->kind == GpuPort::Kind::Location) {
            inputs.push_back(Input{"az_in_" + std::to_string(index), parameter.type, *parameter.port});
        } else if (parameter.port->kind == GpuPort::Kind::StageInput) {
            const std::vector<GpuField>& fields = program.aggregate(parameter.type.name).fields;
            for (size_t f = 0; f < fields.size(); f++) {
                inputs.push_back(Input{"az_in_" + std::to_string(index) + "_" + std::to_string(f), fields[f].type, *fields[f].port});
            }
        }
    }
    bool inputStruct = target == GpuTarget::METAL && !inputs.empty();
    if (inputStruct) {
        appendLine(out, "struct az_stage_in" + tag + " {");
        for (const Input& input : inputs) {
            std::string attr;
            if (input.port.kind == GpuPort::Kind::Location) {
                attr = stage == GpuStage::VERTEX ? "attribute(" + std::to_string(input.port.index) + ")" : metalVarying(input.port, input.type);
            } else {
                attr = "position";
            }
            appendLine(out, "    " + type(input.type) + " " + input.name + " [[" + attr + "]];");
        }
        appendLine(out, "};");
    }
    if (target == GpuTarget::VULKAN) {
        for (const Input& input : inputs) {
            if (input.port.kind != GpuPort::Kind::Location) continue;
            std::string flat = stage == GpuStage::FRAGMENT && isInteger(input.type) ? "flat " : "";
            appendLine(out, "layout(location = " + std::to_string(input.port.index) + ") " + flat + "in " + type(input.type) + " " + input.name + ";");
        }
        for (size_t index = 0; index < outputs.size(); index++) {
            const Output& output = outputs[index];
            if (output.port.kind != GpuPort::Kind::Location) continue;
            std::string flat = stage == GpuStage::VERTEX && isInteger(output.type) ? "flat " : "";
            appendLine(out, "layout(location = " + std::to_string(output.port.index) + ") " + flat + "out " + type(output.type) + " az_out_" +
                                std::to_string(index) + ";");
        }
    } else if (!outputs.empty()) {
        appendLine(out, "struct az_stage_out" + tag + " {");
        for (size_t index = 0; index < outputs.size(); index++) {
            const Output& output = outputs[index];
            std::string decoration;
            if (output.port.kind == GpuPort::Kind::Location) {
                std::string slot = std::to_string(output.port.index);
                if (target == GpuTarget::METAL) {
                    decoration = stage == GpuStage::FRAGMENT ? "[[color(" + slot + ")]]" : "[[" + metalVarying(output.port, output.type) + "]]";
                } else {
                    decoration = stage == GpuStage::FRAGMENT ? ": SV_Target" + slot : ": TEXCOORD" + slot;
                }
            } else {
                decoration = target == GpuTarget::METAL ? "[[position]]" : ": SV_Position";
            }
            std::string flat = target == GpuTarget::DIRECTX && stage == GpuStage::VERTEX && isInteger(output.type) ? "nointerpolation " : "";
            appendLine(out, "    " + flat + type(output.type) + " az_out_" + std::to_string(index) + " " + decoration + ";");
        }
        appendLine(out, "};");
    }
    std::vector<std::string> arguments;
    std::vector<std::string> declarations;
    std::vector<std::string> prelude;
    if (inputStruct) declarations.push_back("az_stage_in" + tag + " az_inputs [[stage_in]]");
    auto inputCode = [&](const Input& input) -> std::string {
        switch (target) {
            case GpuTarget::METAL: return "az_inputs." + input.name;
            case GpuTarget::VULKAN: return input.port.isBuiltin(GpuBuiltin::POSITION) ? "gl_FragCoord" : input.name;
            case GpuTarget::DIRECTX: {
                std::string semantic = input.port.kind == GpuPort::Kind::Location ? "TEXCOORD" + std::to_string(input.port.index) : "SV_Position";
                std::string flat = stage == GpuStage::FRAGMENT && isInteger(input.type) ? "nointerpolation " : "";
                declarations.push_back(flat + type(input.type) + " " + input.name + " : " + semantic);
                return input.name;
            }
        }
        AZORA_UNREACHABLE();
    };
    for (size_t index = 0; index < entry.parameters.size(); index++) {
        const GpuParameter& param = entry.parameters[index];
        std::string spelling = type(param.type);
        const GpuPort& port = *param.port;
        std::string inName = "az_in_" + std::to_string(index);
        switch (port.kind) {
            case GpuPort::Kind::Builtin: {
                const GpuBuiltinInfo& info = gpuBuiltinInfo(port.builtin);
                switch (target) {
                    case GpuTarget::VULKAN: arguments.push_back(spelling + "(" + info.glsl + ")"); break;
                    case GpuTarget::DIRECTX:
                        declarations.push_back(spelling + " " + inName + " : " + info.hlsl);
                        arguments.push_back(inName);
                        break;
                    case GpuTarget::METAL:
                        declarations.push_back(spelling + " " + inName + " [[" + info.metal + "]]");
                        arguments.push_back(inName);
                        break;
                }
                break;
            }
            case GpuPort::Kind::Location: {
                const Input* found = nullptr;
                for (const Input& input : inputs) {
                    if (input.name == inName) {
                        found = &input;
                        break;
                    }
                }
                if (!found) failWith(FailureKind::NoSuchElement, "Collection contains no element matching the predicate.");
                arguments.push_back(inputCode(*found));
                break;
            }
            case GpuPort::Kind::StageInput: {
                std::vector<std::string> fields;
                for (const Input& input : inputs) {
                    if (startsWith(input.name, inName + "_")) fields.push_back(inputCode(input));
                }
                arguments.push_back(constructor(param.type, fields));
                break;
            }
            default: {
                if (target != GpuTarget::METAL) break;
                std::string name = "az_r_" + std::to_string(index);
                switch (port.kind) {
                    case GpuPort::Kind::Storage:
                    case GpuPort::Kind::Uniform:
                        declarations.push_back(metalResource(param, *param.resource()) + " " + name + " [[buffer(" + std::to_string(*port.binding) + ")]]");
                        break;
                    case GpuPort::Kind::Texture:
                        declarations.push_back(textureType(param.type, std::nullopt) + " " + name + " [[texture(" + std::to_string(*port.binding) + ")]]");
                        break;
                    case GpuPort::Kind::SamplerSlot:
                        declarations.push_back("sampler " + name + " [[sampler(" + std::to_string(*port.binding) + ")]]");
                        break;
                    case GpuPort::Kind::Workgroup: prelude.push_back("threadgroup " + declaration(param.type, name) + ";"); break;
                    default: fail("unexpected port");
                }
                arguments.push_back(name);
            }
        }
    }
    if (stage == GpuStage::COMPUTE) {
        int64_t x = entry.workgroup[0];
        int64_t y = entry.workgroup[1];
        int64_t z = entry.workgroup[2];
        switch (target) {
            case GpuTarget::VULKAN:
                appendLine(out, "layout(local_size_x = " + std::to_string(x) + ", local_size_y = " + std::to_string(y) + ", local_size_z = " +
                                    std::to_string(z) + ") in;");
                break;
            case GpuTarget::DIRECTX:
                appendLine(out, "[numthreads(" + std::to_string(x) + ", " + std::to_string(y) + ", " + std::to_string(z) + ")]");
                break;
            case GpuTarget::METAL: appendLine(out, "[[max_total_threads_per_threadgroup(" + std::to_string(x * y * z) + ")]]"); break;
        }
    }
    std::string result = outputs.empty() ? "void" : "az_stage_out" + tag;
    switch (target) {
        case GpuTarget::VULKAN: appendLine(out, "void main() {"); break;
        case GpuTarget::DIRECTX: appendLine(out, result + " " + entryName + "(" + joined(declarations) + ") {"); break;
        case GpuTarget::METAL: {
            std::string qualifier = stage == GpuStage::COMPUTE ? "kernel" : lowercase(gpuStageAnnotation(stage));
            appendLine(out, "[[host_name(\"" + entryName + "\")]] " + qualifier + " " + result + " az_entry" + tag + "(" + joined(declarations) + ") {");
            break;
        }
    }
    for (const std::string& line : prelude) appendLine(out, "    " + line);
    std::string call = symbol + "(" + joined(arguments) + ")";
    if (outputs.empty()) {
        appendLine(out, "    " + call + ";");
    } else {
        appendLine(out, "    " + type(entry.result) + " az_result = " + call + ";");
        if (target != GpuTarget::VULKAN) appendLine(out, "    " + result + " az_output;");
        for (size_t index = 0; index < outputs.size(); index++) {
            const Output& output = outputs[index];
            std::string destination;
            if (target != GpuTarget::VULKAN) destination = "az_output.az_out_" + std::to_string(index);
            else if (output.port.isBuiltin(GpuBuiltin::POSITION)) destination = "gl_Position";
            else destination = "az_out_" + std::to_string(index);
            std::string source = output.member ? "az_result." + *output.member : "az_result";
            appendLine(out, "    " + destination + " = " + source + ";");
        }
        if (target != GpuTarget::VULKAN) appendLine(out, "    return az_output;");
    }
    appendLine(out, "}");
}

std::string GpuEmitter::metalVarying(const GpuPort& port, const GpuType& t) const {
    std::string flat = isInteger(t) ? ", flat" : "";
    return "user(locn" + std::to_string(port.index) + ")" + flat;
}

}  // namespace azora
