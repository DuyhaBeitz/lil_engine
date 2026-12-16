#pragma once

#include "LilEngine.hpp"
#include <tinyfiledialogs/tinyfiledialogs.h>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cctype>


// File types accepted by the editor's drag-and-drop importer.
enum class DroppedFileType {
    Scene,
    Model,
    Texture,
    Sound,
    Font,
    Unsupported
};

inline DroppedFileType DetectDroppedFileType(const std::string& path) {
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return DroppedFileType::Unsupported;

    std::string extension = path.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (extension == ".json") return DroppedFileType::Scene;
    if (extension == ".glb" || extension == ".gltf") return DroppedFileType::Model;
    if (extension == ".png" || extension == ".jpg" || extension == ".jpeg")
        return DroppedFileType::Texture;
    if (extension == ".wav" || extension == ".ogg" || extension == ".mp3")
        return DroppedFileType::Sound;
    if (extension == ".ttf" || extension == ".otf" ||
        extension == ".fnt" || extension == ".bdf")
        return DroppedFileType::Font;

    return DroppedFileType::Unsupported;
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

inline std::vector<std::string>  BrowseTextureDialog() {   
    const char* filters[] = { "*.png", "*.jpeg", "*.jpg" };
    const char* outPath = tinyfd_openFileDialog(
        "Select Texture",           // Title
        "",                          // Default path (empty = current directory)
        3,                          // Number of filters
        filters,                    // Filter array
        "Image files",              // Filter description
        1                           // Allow multiple selections (0 = single)
    );

    return SplitPaths(outPath);
}

inline std::vector<std::string> BrowseModelDialog() {
    const char* filters[] = { "*.glb", "*.gltf" };
    const char* outPath = tinyfd_openFileDialog(
        "Select Model",
        "",
        2,
        filters,
        "Model files",
        1
    );

    return SplitPaths(outPath);
}

inline std::vector<std::string> BrowseSoundDialog() {
    const char* filters[] = { "*.wav", "*.ogg", "*.mp3" };
    const char* outPath = tinyfd_openFileDialog(
        "Select Sound",
        "",
        3,
        filters,
        "Sound files",
        1
    );

    return SplitPaths(outPath);
}

inline std::vector<std::string> BrowseFontDialog() {
    const char* filters[] = { "*.ttf", "*.otf", "*.fnt", "*.bdf" };
    const char* outPath = tinyfd_openFileDialog(
        "Select Font",
        "",
        4,
        filters,
        "Font files",
        1
    );

    return SplitPaths(outPath);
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