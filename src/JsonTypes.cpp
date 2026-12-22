#include "JsonTypes.h"
#include "Logger.h"
#include "ModLoader.h"
#include "ModReader.h"
#include "beatsaber-hook/utils.hpp"
#include "merge-api.h"

#include <rfl/json.hpp>

#include <dlfcn.h>
#include <fstream>
#include <map>
#include <span>
#include <sstream>
#include <unordered_map>
#include <vector>

using Merge::API::MergeFieldDefinition;
using Merge::API::MergeMethodDefinition;
using Merge::API::MergeParameterDefinition;
using Merge::API::MergeTypeDefinition;

// See shared/merge-types.schema.json for the manifest format. Merge-macros
// (https://github.com/Fernthedev/merge-macros) generates these files at build
// time from Rust derive macros, but any tool - or a human - may write one.

namespace Merge::Json {

namespace {

// ---------------------------------------------------------------------------
// Manifest data model (parsed with reflect-cpp)
// ---------------------------------------------------------------------------

struct ParameterDef {
    std::optional<std::string> name;
    std::string type;
    std::optional<uint32_t> attributes;
};
// (reflect-cpp reflects these aggregates automatically)

struct FieldDef {
    std::string name;
    std::string type;
    std::optional<uint32_t> attributes;
};
// (reflect-cpp reflects these aggregates automatically)

struct MethodDef {
    std::string name;
    std::optional<std::string> returnType;
    std::optional<std::vector<ParameterDef>> parameters;
    std::optional<uint32_t> flags;
    std::optional<uint32_t> iflags;
    // symbol to dlsym from the mod's codeFile for the method implementation
    std::optional<std::string> symbol;
    // "Ns.Base.Type::MethodName" virtual method to override
    std::optional<std::string> overrides;
};
// (reflect-cpp reflects these aggregates automatically)

struct TypeDef {
    // Once one field is annotated with rfl::Field, all of them must be.
    // "namespace" is a C++ keyword; the JSON key stays "namespace".
    rfl::Field<"namespace", std::optional<std::string>> ns;
    rfl::Field<"name", std::string> name;
    rfl::Field<"parent", std::optional<std::string>> parent;
    rfl::Field<"interfaces", std::optional<std::vector<std::string>>> interfaces;
    rfl::Field<"attributes", std::optional<uint32_t>> attributes;
    rfl::Field<"typeEnum", std::optional<std::string>> typeEnum;
    rfl::Field<"valueType", std::optional<bool>> valueType;
    rfl::Field<"sizeOffset", std::optional<int32_t>> sizeOffset;
    // An `int32_t` dlsym'd from the codeFile and added to sizeOffset: the
    // byte size of native-only tail fields, which only the compiler knows.
    rfl::Field<"sizeOffsetSymbol", std::optional<std::string>> sizeOffsetSymbol;
    rfl::Field<"fields", std::optional<std::vector<FieldDef>>> fields;
    rfl::Field<"methods", std::optional<std::vector<MethodDef>>> methods;
};
// (reflect-cpp reflects these aggregates automatically)

struct Manifest {
    std::optional<int> schemaVersion;
    std::optional<std::string> assemblyName;
    std::optional<std::string> codeFile;
    std::vector<TypeDef> types;
};
// (reflect-cpp reflects these aggregates automatically)

// ---------------------------------------------------------------------------
// Resolution and building
// ---------------------------------------------------------------------------

// "Ns.Name" split at the last dot. "" namespace for bare names.
void SplitTypeName(std::string_view fullName, std::string &namespaze,
                   std::string &name) {
    auto dot = fullName.rfind('.');
    if (dot == std::string_view::npos) {
        namespaze.clear();
        name = std::string(fullName);
    } else {
        namespaze = std::string(fullName.substr(0, dot));
        name = std::string(fullName.substr(dot + 1));
    }
}

// Shorthand primitive names and their metadata typedef names (namespace is
// always System for these).
bool BuiltinTypedefName(std::string_view ref, std::string &typedefName) {
    static const std::map<std::string_view, std::string_view> builtins{
        {"void", "Void"},            {"object", "Object"},
        {"string", "String"},        {"bool", "Boolean"},
        {"char", "Char"},            {"sbyte", "SByte"},
        {"byte", "Byte"},            {"int16", "Int16"},
        {"uint16", "UInt16"},        {"int32", "Int32"},
        {"uint32", "UInt32"},        {"int64", "Int64"},
        {"uint64", "UInt64"},        {"float", "Single"},
        {"double", "Double"},        {"intptr", "IntPtr"},
        {"uintptr", "UIntPtr"},      {"System.SByte", "SByte"},
        {"System.Byte", "Byte"},     {"System.Int16", "Int16"},
        {"System.UInt16", "UInt16"}, {"System.Int32", "Int32"},
        {"System.UInt32", "UInt32"}, {"System.Int64", "Int64"},
        {"System.UInt64", "UInt64"}, {"System.Single", "Single"},
        {"System.Double", "Double"}, {"System.IntPtr", "IntPtr"},
        {"System.UIntPtr", "UIntPtr"},
    };
    auto it = builtins.find(ref);
    if (it == builtins.end()) {
        return false;
    }
    typedefName = std::string(it->second);
    return true;
}

Il2CppTypeEnum ParseTypeEnum(std::string_view name) {
    if (name == "valuetype")
        return IL2CPP_TYPE_VALUETYPE;
    if (name == "genericinstance")
        return IL2CPP_TYPE_GENERICINST;
    if (name == "array")
        return IL2CPP_TYPE_ARRAY;
    // "class" and "interface" are both classes; interfaces carry the flag in
    // attributes
    return IL2CPP_TYPE_CLASS;
}

struct ManifestLoader {
    std::filesystem::path modDir; // for dlopen of the optional code file
    void *codeHandle = nullptr;
    // "Ns.Name" of types created from this manifest so far, to their byval
    // TypeIndex. Parents and interfaces must be declared before their users.
    std::unordered_map<std::string, TypeIndex> localTypes;

    void CodeHandle(std::string_view codeFile) {
        if (codeHandle || codeFile.empty()) {
            return;
        }
        auto path = modDir / std::filesystem::path(codeFile);
        codeHandle = dlopen(path.c_str(), RTLD_LAZY);
        if (!codeHandle) {
            MLogger.warn("merge_types.json: could not dlopen {}: {}",
                         path.string(), dlerror());
        }
    }

    // Resolve a type reference to a global TypeIndex.
    //   "T[]"        -> single dimensional array of T
    //   "T*"         -> pointer to T
    //   primitive    -> "void", "int32", "float", "string", ...
    //   "Ns.Name"    -> declared here earlier, or existing in the metadata
    TypeIndex ResolveTypeRef(std::string_view ref) {
        if (ref.ends_with("[]")) {
            return Merge::API::CreateSZArrayType(
                ResolveTypeRef(ref.substr(0, ref.size() - 2)));
        }
        if (ref.ends_with('*')) {
            return Merge::API::CreatePointerType(
                ResolveTypeRef(ref.substr(0, ref.size() - 1)));
        }
        std::string builtin;
        if (BuiltinTypedefName(ref, builtin)) {
            return ResolveClassOrTypedef("System", builtin);
        }
        std::string namespaze, name;
        SplitTypeName(ref, namespaze, name);
        auto local = localTypes.find(namespaze + "." + name);
        if (local != localTypes.end()) {
            return local->second;
        }
        return ResolveClassOrTypedef(namespaze, name);
    }

    TypeIndex ResolveClassOrTypedef(const std::string &namespaze,
                                    const std::string &name) {
        auto exact = Merge::API::FindTypeDefinitionIndex(
            namespaze.empty() ? "" : namespaze, name);
        if (exact >= 0) {
            return Merge::API::GetTypeDefinition(exact)->byvalTypeIndex;
        }
        // Case-insensitive fallback. Manifests written from Rust binding
        // paths (bs-cordl-rust and friends) spell metadata names through
        // Rust's PascalCase mangling, which is lossy: `Monobehaviour` for
        // `MonoBehaviour`. A misspelled type is a fatal error either way,
        // so retrying ignoring case can only turn a crash into a hit; the
        // first match wins if several differ only by case.
        static const auto eqi = [](std::string_view a, std::string_view b) {
            return a.size() == b.size() &&
                   std::equal(a.begin(), a.end(), b.begin(),
                              [](char x, char y) {
                                  return std::tolower(static_cast<unsigned char>(x)) ==
                                         std::tolower(static_cast<unsigned char>(y));
                              });
        };
        auto &builder = ModLoader::metadataBuilder;
        for (auto &def : builder.typeDefinitions) {
            if (!eqi(&builder.string[def.nameIndex], name) ||
                !eqi(&builder.string[def.namespaceIndex], namespaze)) {
                continue;
            }
            MLogger.info(
                "merge_types.json: resolved {}.{} case-insensitively to {}.{}",
                namespaze, name,
                &builder.string[def.namespaceIndex],
                &builder.string[def.nameIndex]);
            return def.byvalTypeIndex;
        }
        SAFE_ABORT("merge_types.json: type {}.{} not found in metadata",
                   namespaze, name);
    }

    Il2CppMethodPointer ResolveSymbol(const std::string &symbol) {
        if (!codeHandle) {
            MLogger.warn(
                "merge_types.json: symbol {} requested but no codeFile loaded",
                symbol);
            return nullptr;
        }
        auto *ptr = dlsym(codeHandle, symbol.c_str());
        if (!ptr) {
            MLogger.warn("merge_types.json: symbol {} not found", symbol);
        }
        return reinterpret_cast<Il2CppMethodPointer>(ptr);
    }

    /// The native tail size a type exports. Allocating less than the mod's
    /// code writes would corrupt the GC heap, so a missing symbol aborts.
    int32_t ResolveSizeSymbol(const std::string &symbol,
                              std::string_view namespaze,
                              std::string_view name) {
        void *ptr = codeHandle ? dlsym(codeHandle, symbol.c_str()) : nullptr;
        if (!ptr) {
            SAFE_ABORT("merge_types.json: {}.{} needs size symbol {}, which "
                       "the codeFile does not export",
                       namespaze, name, symbol);
        }
        return *static_cast<const int32_t *>(ptr);
    }

    void Load(Manifest &manifest) {
        auto version = manifest.schemaVersion.value_or(1);
        if (version != 1) {
            SAFE_ABORT("merge_types.json: unsupported schemaVersion {}",
                       version);
        }
        std::string assemblyName =
            manifest.assemblyName.value_or("MergeTypes");
        CodeHandle(manifest.codeFile.value_or(""));

        AssemblyIndex assembly =
            Merge::API::FindAssemblyIndex(assemblyName);
        if (assembly < 0) {
            assembly = Merge::API::CreateAssembly(assemblyName);
        }
        ImageIndex image =
            Merge::API::CreateImage(assembly, assemblyName);

        for (auto &t : manifest.types) {
            CreateType(image, t);
        }
    }

    void CreateType(ImageIndex image, TypeDef &t) {
        // Unpack the rfl::Field wrappers once.
        auto &ns = t.ns.value();
        auto &name = t.name.value();
        auto &parent = t.parent.value();
        auto &interfaces = t.interfaces.value();
        auto &attributes = t.attributes.value();
        auto &typeEnumName = t.typeEnum.value();
        auto &valueType = t.valueType.value();
        auto &sizeOffset = t.sizeOffset.value();
        auto &sizeOffsetSymbol = t.sizeOffsetSymbol.value();
        auto &fields = t.fields.value();
        auto &methods = t.methods.value();

        MergeTypeDefinition typeDef;
        std::string namespaze = ns.value_or("");
        typeDef.namespaze = namespaze;
        typeDef.name = name;
        typeDef.attrs = static_cast<uint16_t>(attributes.value_or(0));
        typeDef.typeEnum = ParseTypeEnum(typeEnumName.value_or("class"));
        typeDef.valueType = valueType.value_or(
            typeDef.typeEnum == IL2CPP_TYPE_VALUETYPE);

        TypeIndex parentIndex = -1;
        if (parent.has_value()) {
            parentIndex = ResolveTypeRef(*parent);
        } else if (typeDef.typeEnum == IL2CPP_TYPE_CLASS ||
                   typeDef.typeEnum == IL2CPP_TYPE_VALUETYPE) {
            parentIndex = ResolveTypeRef("System.Object");
        }
        typeDef.parent = parentIndex;

        std::vector<TypeIndex> interfaceTypes;
        if (interfaces.has_value()) {
            for (auto &i : *interfaces) {
                interfaceTypes.push_back(ResolveTypeRef(i));
            }
        }
        typeDef.interfaces = std::span(interfaceTypes);

        TypeDefinitionIndex typeIdx = Merge::API::CreateTypes(
            image, std::span<MergeTypeDefinition>(&typeDef, 1));
        localTypes[namespaze + "." + name] =
            Merge::API::GetTypeDefinition(typeIdx)->byvalTypeIndex;

        int32_t extraSize = sizeOffset.value_or(0);
        if (sizeOffsetSymbol.has_value()) {
            extraSize += ResolveSizeSymbol(*sizeOffsetSymbol, namespaze, name);
        }
        if (extraSize != 0) {
            Merge::API::OffsetSize(typeIdx, extraSize);
        }

        if (fields.has_value()) {
            CreateFields(image, typeIdx, *fields);
        }
        if (methods.has_value()) {
            CreateMethods(image, typeIdx, *methods);
        }
    }

    void CreateFields(ImageIndex image,
                      TypeDefinitionIndex typeIdx,
                      std::vector<FieldDef> &defs) {
        if (defs.empty()) {
            return;
        }
        std::vector<MergeFieldDefinition> fields;
        for (auto &f : defs) {
            MergeFieldDefinition field;
            field.name = f.name; // backed by the parsed document's strings
            field.type = ResolveTypeRef(f.type);
            field.attrs =
                static_cast<uint16_t>(f.attributes.value_or(1)); // public
            fields.push_back(field);
        }
        Merge::API::CreateFields(image, typeIdx, std::span(fields));
    }

    void CreateMethods(ImageIndex image,
                       TypeDefinitionIndex typeIdx,
                       std::vector<MethodDef> &defs) {
    
        for (auto &m : defs) {
            std::vector<MergeParameterDefinition> params;
            if (m.parameters.has_value()) {
                for (auto &p : *m.parameters) {
                    MergeParameterDefinition param;
                    // NOT `value_or`: it returns a temporary string the
                    // string_view would point into; *p outlives the whole
                    // load, and the fallback is a static literal.
                    param.name = p.name ? std::string_view{*p.name}
                                        : std::string_view{"PARAM"};
                    param.type = ResolveTypeRef(p.type);
                    param.attrs =
                        static_cast<uint16_t>(p.attributes.value_or(0));
                    params.push_back(param);
                }
            }

            MergeMethodDefinition method;
            method.name = m.name;
            method.parameters = std::span(params);
            method.returnType = m.returnType.has_value()
                                    ? ResolveTypeRef(*m.returnType)
                                    : ResolveTypeRef("void");
            method.methodPointer = m.symbol.has_value()
                                       ? ResolveSymbol(*m.symbol)
                                       : nullptr;
            method.invoker = nullptr;
            method.flags = static_cast<uint16_t>(m.flags.value_or(0));
            method.iflags = static_cast<uint16_t>(m.iflags.value_or(0));

            MethodIndex methodIdx = Merge::API::CreateMethods(
                image, typeIdx, std::span<MergeMethodDefinition>(&method, 1));

            if (m.overrides.has_value()) {
                ApplyOverride(typeIdx, methodIdx, params.size(),
                              *m.overrides);
            }
        }
    }

    void ApplyOverride(TypeDefinitionIndex typeIdx,
                       MethodIndex methodIdx,
                       size_t paramCount, std::string_view overrideRef) {
            // "Ns.Base.Type::MethodName"
        auto sep = overrideRef.find("::");
        if (sep == std::string_view::npos) {
            MLogger.error("merge_types.json: bad overrides reference {}",
                          overrideRef);
            return;
        }
        std::string baseNs, baseName;
        SplitTypeName(overrideRef.substr(0, sep), baseNs, baseName);
        std::string_view baseMethodName = overrideRef.substr(sep + 2);
        TypeDefinitionIndex baseIdx =
            Merge::API::FindTypeDefinitionIndex(baseNs, baseName);
        if (baseIdx < 0) {
            MLogger.error("merge_types.json: override base {}.{} not found",
                          baseNs, baseName);
            return;
        }
        MethodIndex baseMethod = Merge::API::FindMethodDefinitionIndex(
            baseIdx, baseMethodName, static_cast<uint16_t>(paramCount));
        if (baseMethod < 0) {
            MLogger.error(
                "merge_types.json: base method {} on {}.{} not found with {} "
                "parameters",
                baseMethodName, baseNs, baseName, paramCount);
            return;
        }
        Merge::API::OverridesMap overrides{{methodIdx, baseMethod}};
        Merge::API::SetMethodOverrides(typeIdx, overrides);
    }
};

} // namespace

bool LoadFile(const std::filesystem::path &path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }
    std::stringstream ss;
    ss << file.rdbuf();
    const std::string text = ss.str();
    // LoadAll feeds every .json in the mods tree through here (each mod
    // ships its own manifest, e.g. chroma.json). A file is a Merge
    // manifest when it carries `schemaVersion`; the legacy `merge_types*`
    // naming predates the mandatory marker and loads unconditionally.
    // Anything else is somebody else's JSON: skipped quietly.
    const bool legacy = path.filename().string().starts_with("merge_types");
    if (!legacy && text.find("\"schemaVersion\"") == std::string::npos) {
        return false;
    }
    auto parsed = rfl::json::read<Manifest>(text);
    if (!parsed) {
        MLogger.error("merge_types.json: error reading {}: {}", path.string(),
                      parsed.error().what());
        return false;
    }
    MLogger.info("Loading declarative types from {}", path.string());
    ManifestLoader loader{path.parent_path()};
    loader.Load(*parsed);
    return true;
}

void LoadAll() {
    // Every .json in the mods directory (and one level down, inside mod
    // folders) is offered to LoadFile, which accepts only Merge
    // manifests: `schemaVersion`-marked files under any name
    // (chroma.json, ...), or the legacy merge_types*.json naming.
    std::error_code ec;
    auto directory = ModReader::GetModsDirectory();
    for (const auto &entry :
         std::filesystem::directory_iterator(directory, ec)) {
        if (ec) {
            return;
        }
        if (entry.is_directory()) {
            std::error_code innerEc;
            for (const auto &inner : std::filesystem::directory_iterator(
                     entry.path(), innerEc)) {
                if (innerEc) {
                    break;
                }
                if (inner.is_regular_file() &&
                    inner.path().extension() == ".json") {
                    LoadFile(inner.path());
                }
            }
        } else if (entry.path().extension() == ".json") {
            LoadFile(entry.path());
        }
    }
}

} // namespace Merge::Json
