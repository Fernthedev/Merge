#pragma once

#include <filesystem>

class ModReader {
public:
    static void *ReadBaseMetadata();

    // The directory Merge looks in for declarative mods: directories (or
    // loose merge_types*.json files) describing types to build before il2cpp
    // initializes. See JsonTypes.h.
    static std::filesystem::path GetModsDirectory();

private:
    static void *ReadFile(std::filesystem::path path);
};
