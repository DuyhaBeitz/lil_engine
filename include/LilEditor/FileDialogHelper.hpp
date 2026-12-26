#pragma once

#include "LilEngine.hpp"
#include <tinyfiledialogs/tinyfiledialogs.h>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cctype>


enum class AssetFileType {
    Model,
    Texture,
    Sound,
    Font,
    Unsupported
};

inline AssetFileType DetectAssetFileType(const std::string& path) {
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return AssetFileType::Unsupported;

    std::string extension = path.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (extension == ".glb" || extension == ".gltf") return AssetFileType::Model;
    if (extension == ".png" || extension == ".jpg" || extension == ".jpeg")
        return AssetFileType::Texture;
    if (extension == ".wav" || extension == ".ogg" || extension == ".mp3")
        return AssetFileType::Sound;
    if (extension == ".ttf" || extension == ".otf" ||
        extension == ".fnt" || extension == ".bdf")
        return AssetFileType::Font;

    return AssetFileType::Unsupported;
}

// Raylib owns the returned file-path list, so copy its paths before unloading it.
inline std::vector<std::string> CollectDroppedFiles() {
    std::vector<std::string> paths;
    if (!IsFileDropped()) return paths;

    FilePathList dropped = LoadDroppedFiles();
    paths.reserve(dropped.count);

    for (unsigned int i = 0; i < dropped.count; ++i) {
        if (dropped.paths[i] && dropped.paths[i][0] != '\0')
            paths.emplace_back(dropped.paths[i]);
    }

    UnloadDroppedFiles(dropped);
    return paths;
}

inline std::vector<std::string> SplitPaths(const char* browse_result) {
    std::vector<std::string> paths;

    if (browse_result) {
        std::stringstream ss(browse_result);
        std::string token;

        while (std::getline(ss, token, '|')) {
            if (!token.empty()) {
                paths.push_back(token);
            }
        }
    }
    else {
        LIL_LOG_INFO("User pressed cancel or an error occurred.");
    }
    return paths;
}

inline std::vector<std::string> BrowseAssetFilesDialog() {
    return SplitPaths(tinyfd_openFileDialog("Import Files", "", 0, nullptr, nullptr, 1));
}

inline const char* BrowseAssetFolderDialog() {
    return tinyfd_selectFolderDialog("Import Folder", "");
}

inline const char* BrowseSceneDialog() {
    const char* filters[] = { "*.json"};
    const char* outPath = tinyfd_openFileDialog(
        "Select scene",
        "",
        1,
        filters,
        "Scene files",
        0
    );

    if (outPath) {
        return outPath;
    }
    else {
        LIL_LOG_INFO("User pressed cancel or an error occurred.");
        return nullptr;
    }
}

inline const char* SaveSceneDialog() {
    const char* filters[] = { "*.json" };

    const char* outPath = tinyfd_saveFileDialog(
        "Save scene",
        "scene.json",
        1,
        filters,
        "Scene files"
    );

    if (outPath) {
        return outPath;
    } else {
        LIL_LOG_INFO("User pressed cancel or an error occurred.");
        return nullptr;
    }
}