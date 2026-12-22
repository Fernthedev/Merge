# Merge

il2cpp pre-init metadata edit library. Merge runs before il2cpp finishes
initializing, hooks metadata registration, and injects additional types,
methods, fields, assemblies and images into the game's metadata.

This branch (`dev/qpm2`) is a QPM v2 / qpm2 (QPM.CLI) port on top of the
`il2cpp_v31` branch, bumped to `libil2cpp` v39, `beatsaber-hook` v10,
`paper2_scotland2` 4.x, `flamingo` 1.3 and `capstone` 5.x.

## Usage

```bash
qpm2 restore
qpm2 build        # or: qpm2 s build
```

## Declarative types: JSON manifests

Mods can declare types **at build time** instead of calling the C++ API at
runtime. Drop a manifest into the mods directory (or into your mod's
subdirectory); Merge loads every manifest it finds while initializing,
before il2cpp registers any metadata, and builds the types through
`Merge::API`.

**Each mod ships its own manifest file**, named however you like -
`chroma.json`, `my-mod.json` - so mods sharing the Mods directory never
collide. Any `*.json` carrying a `schemaVersion` field is a manifest;
files under the legacy `merge_types*.json` name load without the marker,
and everything else (somebody else's JSON) is skipped.

This is the format [merge-rs](https://github.com/QuestPackageManager/merge-rs)
emits from Rust (named after your crate); anything that produces the JSON works.
The schema is documented in [`shared/merge-types.schema.json`](shared/merge-types.schema.json).

```json
{
  "schemaVersion": 1,
  "assemblyName": "MyMod",
  "types": [
    {
      "namespace": "GlobalNamespace",
      "name": "MyComponent",
      "parent": "UnityEngine.MonoBehaviour",
      "interfaces": ["System.IDisposable"],
      "fields": [
        { "name": "amount", "type": "System.Int32" },
        { "name": "label", "type": "System.String" }
      ],
      "methods": [
        {
          "name": "GetAmount",
          "returnType": "System.Int32",
          "parameters": [],
          "flags": 386,
          "symbol": "mymod_GetAmount",
          "overrides": "UnityEngine.Object::Finalize"
        }
      ]
    }
  ]
}
```

Type references (`parent`, field/method types) are strings:

| Syntax | Meaning |
| --- | --- |
| `"Ns.Name"` | an existing type, or a type declared earlier in this file |
| `"int32"`, `"bool"`, `"float"`, `"string"`, `"void"`, ... | primitives |
| `"T[]"` | single-dimensional array of `T` |
| `"T*"` | pointer to `T` |

`sizeOffsetSymbol` names an `int32` that is `dlsym`'d from `codeFile` and added to
`sizeOffset`: the byte size of native-only fields, which only the mod's compiler
knows. merge-rs emits it for `#[merge(native)]` fields. A missing symbol
aborts, since allocating less than the mod writes would corrupt the heap.

`symbol` is `dlsym`'d from `codeFile` (a `.so` next to the manifest) and used
as the method pointer; `null` produces declaration-only methods that you hook
later. `overrides` maps the created method onto a virtual method of a parent
or interface (v31+ `OverridesMap`).

## C++ API

The runtime C++ API (`shared/merge-api.h`) and its C ABI
(`shared/merge-capi.h`) are unchanged in spirit; see the original docs below.

## Platform Support

Built against libil2cpp metadata v39 (Unity 2021.11+ / current Quest Beat
Saber). The xref-driven hooks in `ModLoader::Initialize` follow the v31
disassembly patterns and **have not been re-validated against the v39
library** - expect to re-tune `XRefHelper` walks on device, and see
`MetadataBuilder`'s v39 header adaptation (sections are now
`{offset, size, count}` records).

## Example

```c++
#include "merge-api.h"

using namespace Merge::API;

void CreateExampleClass() {
    TypeDefinitionIndex objectIdx = FindTypeDefinitionIndex("System", "Object");
    CRASH_UNLESS(objectIdx >= 0);

    AssemblyIndex assembly = CreateAssembly("NewAssembly");
    ImageIndex image = CreateImage(assembly, "NewAssembly.dll");
    // ... see src/Tests for full type/method/field creation
}
```
