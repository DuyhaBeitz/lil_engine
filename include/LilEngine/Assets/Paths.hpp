#pragma once

#include <string>
#include <vector>

namespace Lil::Assets {
    // Keys use '/' and are relative to the project's assets directory.
    std::string AssetPath(const std::string& key);
    std::string AssetKey(const std::string& filename);

    // Imports never overwrite another project file. Files already in assets keep their keys.
    void CreateDirectory(const std::string& directory);
    std::string ImportFile(const std::string& source, const std::string& directory = "");
    std::vector<std::string> ImportFolder(const std::string& source, const std::string& directory = "");

    // Typed loaders skip unavailable files. Explicit imports still report errors to the caller.
    std::string ResolveAssetFile(const std::string& key, const std::string& filename);
    std::string PrepareAsset(const std::string& key, const std::string& filename);
}
