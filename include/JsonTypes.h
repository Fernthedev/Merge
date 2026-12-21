#pragma once

#include <filesystem>
#include <string_view>

namespace Merge::Json {

// Load every declarative mod in the mods directory: each directory containing
// a merge_types.json (see shared/merge-types.schema.json) gets its types
// built through Merge::API before il2cpp initializes.
//
// Must be called after ModLoader::Initialize has prepared the metadata
// builder; ModLoader::Initialize calls it.
void LoadAll();

// Load and build one merge_types.json manifest. Returns whether it succeeded.
bool LoadFile(const std::filesystem::path &path);

} // namespace Merge::Json
