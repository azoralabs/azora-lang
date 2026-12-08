// The GPU compiler's view of a program: its targets and stages, the types a
// shader may hold, the interface attributes an entry point declares, and the
// checked declarations of a GPU source with the modules it imports.
//
// A GPU source is an ordinary Azora file headed `@Execution("GPU") module name`
// (or any `.azgpu` file), parsed by the common parser. GpuProgram checks its
// declarations; GpuEmitter and GpuBody render it in Metal, GLSL (for SPIR-V) or
// HLSL (for DXIL).
#pragma once

#include "base/arena.h"
#include "base/ordered.h"
#include "frontend/ast.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace azora {

enum class GpuTarget { METAL, VULKAN, DIRECTX };

/** The file extension a target's shader binary takes: `metallib`, `spv` or `dxil`. */
const char* gpuExtension(GpuTarget target);
/** The profile a target compiles for unless `--profile` says otherwise. */
const char* gpuDefaultProfile(GpuTarget target);
/** The target an argument names: its extension (with or without a dot) or its name in any case. */
std::optional<GpuTarget> gpuTargetFromArgument(const std::string& argument);

enum class GpuStage { VERTEX, FRAGMENT, COMPUTE };

/** The attribute that declares the stage: `Vertex`, `Fragment` or `Compute`. */
const char* gpuStageAnnotation(GpuStage stage);
/** The stage's name for glslangValidator (`vert`, `frag`, `comp`). */
const char* gpuGlslStage(GpuStage stage);
/** The stage's shader-model prefix for dxc (`vs`, `ps`, `cs`). */
const char* gpuShaderModelPrefix(GpuStage stage);

/** One rendered shader source and the entry points it holds. */
struct GpuShaderSource {
    std::string text;
    std::string entry;
    GpuStage stage = GpuStage::COMPUTE;
    std::string backendEntry;
    /** Every entry point a Metal library holds (one for the other targets). */
    std::vector<std::string> entries;
};

/** A source line a GPU error points at. */
struct GpuSite {
    std::string file;
    int32_t line = 1;

    /** Fails with GpuCompile "<file>:<line>: <message>". */
    [[noreturn]] void fail(const std::string& message) const;
    void require(bool condition, const std::string& message) const {
        if (!condition) fail(message);
    }
};

/** Fails with GpuCompile [message] as it is. */
[[noreturn]] void failGpu(const std::string& message);

enum class GpuScalar { BOOL, INT, UINT, FLOAT, UNIT };

/** The scalar's Azora name (`Float`) and its name in shader code (`float`). */
const char* gpuSourceName(GpuScalar scalar);
const char* gpuShaderName(GpuScalar scalar);

/** The shapes a texture comes in, and how a coordinate addresses one. */
enum class GpuTextureShape { PLANE, VOLUME, CUBE, LAYERS };

int gpuShapeCoordinates(GpuTextureShape shape);
const char* gpuShapeMetal(GpuTextureShape shape);
const char* gpuShapeGlsl(GpuTextureShape shape);
const char* gpuShapeHlsl(GpuTextureShape shape);

/** What a shader may do with a texture: sample it (colour or depth), write it, or read and write it. */
enum class GpuTextureAccess { SAMPLE, DEPTH, WRITE, READ_WRITE };

/** A type a GPU value or resource has. Two types are equal when their kind and every field of that kind are. */
struct GpuType {
    enum class Kind {
        /** A scalar or vector of [scalar] with [width] components (Unit is a scalar). */
        Numeric,
        /** A square Float matrix of [size] columns, each a Float[size] (column-major on every target). */
        Matrix,
        /** `Array<Element, Size>`: [size] values of [element], laid out in a row. */
        FixedArray,
        /** A texture called [name] of [shape] and [access]. */
        Texture,
        /** A sampler; [comparison] for a CompareSampler. */
        Sampler,
        /** An Int or UInt in a storage buffer or workgroup array changed only by atomic operations. */
        Atomic,
        /** A pack or enum the program declares, by [name]. */
        Named,
    };

    Kind kind = Kind::Numeric;
    GpuScalar scalar = GpuScalar::FLOAT;
    int32_t width = 1;
    int32_t size = 0;
    std::shared_ptr<const GpuType> element;
    std::string name;
    GpuTextureShape shape = GpuTextureShape::PLANE;
    GpuTextureAccess access = GpuTextureAccess::SAMPLE;
    bool comparison = false;

    static GpuType numeric(GpuScalar scalar, int32_t width = 1);
    static GpuType matrix(int32_t size);
    static GpuType fixedArray(const GpuType& element, int32_t size);
    static GpuType texture(const std::string& name, GpuTextureShape shape, GpuTextureAccess access);
    static GpuType sampler(bool comparison);
    static GpuType atomic(GpuScalar scalar);
    static GpuType named(const std::string& name);

    bool is(Kind k) const { return kind == k; }
    /** A matrix's column type. */
    GpuType column() const { return numeric(GpuScalar::FLOAT, size); }
    /** An atomic's value type. */
    GpuType value() const { return numeric(scalar); }
    bool writable() const { return access == GpuTextureAccess::WRITE || access == GpuTextureAccess::READ_WRITE; }
    bool depth() const { return access == GpuTextureAccess::DEPTH; }

    bool operator==(const GpuType& other) const;
    /** The type as messages spell it: `Float3`, `Float4x4`, `Array<Float, 4>`, a texture's or pack's name. */
    std::string text() const;
};

GpuType gpuBool();
GpuType gpuInt();
GpuType gpuUInt();
GpuType gpuFloat();
GpuType gpuUnit();
GpuType gpuFloat4();
GpuType gpuUInt3();

enum class GpuBuiltin { VERTEX_INDEX, INSTANCE_INDEX, GLOBAL_ID, LOCAL_ID, GROUP_ID, LOCAL_INDEX, POSITION, FRONT_FACING };

/** A built-in input's attribute name, stage, type and spelling in each dialect. */
struct GpuBuiltinInfo {
    const char* annotation;
    GpuStage stage;
    GpuType type;
    const char* glsl;
    const char* hlsl;
    const char* metal;
};

const GpuBuiltinInfo& gpuBuiltinInfo(GpuBuiltin builtin);
/** Every built-in, in declaration order. */
const std::vector<GpuBuiltin>& gpuBuiltins();

/** How a parameter or field meets the world outside the shader. */
struct GpuPort {
    enum class Kind {
        /** A vertex attribute or interpolated value at [index]. */
        Location,
        /**
         * A storage buffer ([binding] on an entry point, none on a function it is passed to).
         * [constant]: `@Constant`, a small read-only buffer Metal keeps in its constant address space.
         */
        Storage,
        Uniform,
        /** A texture; [format] is the texel format a written texture declares for SPIR-V. */
        Texture,
        SamplerSlot,
        /** Memory shared by a compute workgroup (an entry point's parameter, passed on to functions). */
        Workgroup,
        /** A fragment entry's input pack: its fields carry the vertex stage's outputs. */
        StageInput,
        Builtin,
    };

    Kind kind = Kind::Location;
    int32_t index = 0;
    std::optional<int32_t> binding;
    bool writable = false;
    bool constant = false;
    std::string format;
    GpuBuiltin builtin = GpuBuiltin::POSITION;

    static GpuPort location(int32_t index);
    static GpuPort storage(std::optional<int32_t> binding, bool writable, bool constant);
    static GpuPort uniform(std::optional<int32_t> binding);
    static GpuPort textureSlot(std::optional<int32_t> binding, const std::string& format);
    static GpuPort samplerSlot(std::optional<int32_t> binding);
    static GpuPort workgroup();
    static GpuPort stageInput();
    static GpuPort builtinPort(GpuBuiltin builtin);

    bool isBuiltin(GpuBuiltin b) const { return kind == Kind::Builtin && builtin == b; }
};

/** Texel formats a written texture may declare (Metal and DXIL ignore them; SPIR-V images need one). */
const OrderedMap<std::string, std::string>& gpuTextureFormats();

struct GpuField {
    std::string name;
    GpuType type;
    bool mutable_ = false;
    std::optional<GpuPort> port;
};

struct GpuCase {
    std::string name;
    int32_t index = 0;
    std::vector<GpuType> payload;

    /** The struct field that holds payload value [indexInPayload]. */
    std::string field(size_t indexInPayload) const;
};

struct GpuAggregate {
    std::string name;
    GpuSite site;
    std::vector<GpuField> fields;
    std::vector<GpuCase> cases;
    bool tagged = false;

    GpuType type() const { return GpuType::named(name); }
    bool plainEnum() const { return !cases.empty() && !tagged; }
    /** The types its layout is made of: the fields', then every case's payload. */
    std::vector<GpuType> dependencies() const;
};

/** How a resource is reached: never copied, always passed on by reference (Metal) or bound globally (SPIR-V, DXIL). */
enum class GpuResource { STORAGE, READ_STORAGE, CONSTANT, UNIFORM, TEXTURE, SAMPLER, WORKGROUP };

/**
 * A function parameter. Its resource says how a value that is not copied reaches
 * it - a buffer, a uniform block, a texture, a sampler, a workgroup array - and is
 * none for plain values.
 */
struct GpuParameter {
    std::string name;
    GpuType type;
    std::optional<GpuPort> port;

    std::optional<GpuResource> resource() const;
};

struct GpuFunction {
    FuncDecl decl;
    std::string file;
    const GpuAggregate* owner = nullptr;
    std::vector<GpuParameter> parameters;
    GpuType result;
    std::optional<GpuStage> stage;
    std::vector<int32_t> workgroup;
    std::optional<GpuPort> resultPort;

    GpuSite site() const { return GpuSite{file, decl.line}; }
    bool receiver() const { return owner != nullptr && decl.declaresReceiver; }
    bool mutableReceiver() const { return receiver() && decl.receiverModifier == ParamModifier::EXCLUSIVE; }
    /** `Type.name` for a member, `name` otherwise. */
    std::string displayName() const;
    /** The function's name in shader code. */
    std::string symbol() const;
};

struct GpuConstant {
    TopLevelFinDecl decl;
    std::string file;
};

/** A sampler declared once at the top level: `fin linear = Sampler(.Linear, .Repeat, .Linear)`. */
struct GpuStaticSampler {
    std::string name;
    bool comparison = false;
    std::string filter;
    std::string address;
    std::string mip;
    std::string compare;
    int32_t slot = 0;
};

/**
 * A name as shader code spells it: its length in UTF-16 units, `_`, then its
 * ASCII letters and digits as they are and every other unit as `_<hex>_`. The
 * length prefix keeps names made of different parts apart, and the escapes keep
 * Unicode and names a target reserves out of generated code.
 */
std::string gpuName(const std::string& name);

/** A GPU source, with the modules it imports, checked declaration by declaration. */
struct GpuProgram {
    GpuProgram(Arena& arena, const std::string& source, const std::string& file, std::vector<std::string> importPaths = {});

    Arena& arena;
    OrderedMap<std::string, std::shared_ptr<GpuAggregate>> aggregates;
    OrderedMap<std::string, std::shared_ptr<GpuFunction>> functions;
    OrderedMap<std::string, GpuConstant> constants;
    OrderedMap<std::string, GpuStaticSampler> samplers;

    /** The type [ref] names; Unit only when [allowUnit]. */
    GpuType type(const TypeRef& ref, const GpuSite& site, bool allowUnit = false) const;
    std::optional<GpuType> findType(const std::string& name) const;
    /** The aggregate [name] declares; fails as a missing map key would when there is none. */
    const GpuAggregate& aggregate(const std::string& name) const;
    /** The aggregate [name] declares, or nullptr. */
    const GpuAggregate* findAggregate(const std::string& name) const;
    /** A value that can be copied, stored in a local or a field: no resources, no atomics. */
    bool valueType(const GpuType& type) const;

    std::vector<const GpuFunction*> entries() const;
    const GpuFunction& selectEntry(const std::optional<std::string>& entry) const;

private:
    std::string file;
    std::vector<std::string> importPaths;
    GpuSite root;
    OrderedMap<std::string, Program> units;
    OrderedMap<std::string, std::pair<TopLevel, GpuSite>> aggregateDeclarations;
    std::optional<OrderedMap<std::string, std::string>> modules;

    Program parse(const std::string& source, const std::string& path);
    void loadImports(const std::string& path, OrderedSet<std::string>& visiting);
    const OrderedMap<std::string, std::string>& localModules();
    void declareType(const std::string& name, const TopLevel& item, const std::string& path, int32_t line);
    bool isType(const std::string& name) const { return findType(name).has_value(); }
    GpuAggregate makeAggregate(const TopLevel& item, const GpuSite& site);
    void registerConstant(const TopLevelFinDecl& item, const std::string& path);
    void registerFunction(const FuncDecl& decl, const std::string& path, const GpuAggregate* owner);
    void validateHelper(const GpuFunction& function) const;
    void validateInterface(const GpuFunction& function) const;
    std::optional<GpuPort> port(const std::vector<Annotation>& annotations, const GpuSite& site) const;
    std::optional<int32_t> binding(const Annotation& attribute, const GpuSite& site) const;
    std::optional<GpuStaticSampler> staticSampler(const TopLevelFinDecl& item, const GpuSite& site) const;
    bool packType(const GpuType& type) const;
    bool uniformType(const GpuType& type) const;
    bool storageElement(const GpuType& type, bool writable) const;
};

/** The import leaves of [use]: its specs with every group opened into its members. */
std::vector<ImportSpec> gpuImportLeaves(const TopLevelUseImport& use);

namespace GpuCompiler {

/**
 * Compiles [entry] (or the only entry point) of [source]. Imports other than
 * `gpustdlib.*` name the `@Execution("GPU")` module header of an Azora file found
 * under [file]'s directory, [importPaths], or the folders listed in AZORA_GPU_PATH
 * (separated by `:`).
 */
GpuShaderSource compile(const std::string& source, const std::string& file, GpuTarget target,
                        const std::optional<std::string>& entry = std::nullopt, const std::vector<std::string>& importPaths = {});

/**
 * Every entry point of [source]: for Metal one library holding them all, for
 * SPIR-V and DXIL one module per entry point (those formats hold a single stage each).
 */
std::vector<GpuShaderSource> compileAll(const std::string& source, const std::string& file, GpuTarget target,
                                        const std::vector<std::string>& importPaths = {});

/** Checks every declaration of [source], used or not. */
void check(const std::string& source, const std::string& file, const std::vector<std::string>& importPaths = {});

}  // namespace GpuCompiler

}  // namespace azora
