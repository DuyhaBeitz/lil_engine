#include "Assets/Paths.hpp"
#include "utils/NameHelper.hpp"

#include <raylib.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace Lil::Assets {
    namespace fs = std::filesystem;

    static std::string Normalize(std::string path) {
        std::replace(path.begin(), path.end(), '\\', '/');
        return fs::path(path).lexically_normal().generic_string();
    }

    std::string AssetPath(const std::string& key) {
        if (key.empty() || key == "None" || IsAssetGenerated(key) || key.front() == '/' ||
            key.back() == '/' || key.find_first_of(":\\") != std::string::npos ||
            key.find('\0') != std::string::npos || key != Normalize(key) ||
            key == "." || key == ".." || key.starts_with("../"))
            throw std::invalid_argument("Invalid asset key: " + key);
        return "assets/" + key;
    }

    // Also works for packaged assets (Android), where ordinary filesystem queries
    // cannot see the files raylib opens.
    static std::string LocalKey(const std::string& filename) {
        std::string path = Normalize(filename);
        if (fs::path(path).is_absolute())
            path = fs::path(path).lexically_relative(fs::current_path()).generic_string();
        return path.starts_with("assets/") ? path.substr(7) : "";
    }

    std::string AssetKey(const std::string& filename) {
        std::string key = LocalKey(filename);
        if (key.empty()) key = NameFromPath(filename);
        if (!key.empty() && key != "None") AssetPath(key);
        return key;
    }

    static void CheckDestination(const fs::path& path) {
        fs::path current;
        for (const auto& part : path) {
            current /= part;
            if (fs::is_symlink(current))
                throw std::runtime_error("Cannot import through a symbolic link: " + current.string());
        }
    }

    void CreateDirectory(const std::string& directory) {
        fs::path path = directory.empty() ? "assets" : AssetPath(directory);
        CheckDestination(path);
        fs::create_directories(path);
    }

    std::string PrepareAsset(const std::string& key, const std::string& filename) {
        std::string dest = AssetPath(key);
        if (LocalKey(filename) == key) return dest;

        CheckDestination(dest);
        if (fs::exists(dest)) {
            // Loading the same external file again (e.g. its animations) is safe.
            // Refuse to replace an unrelated asset with the same name.
            if (fs::is_regular_file(dest) && fs::file_size(filename) == fs::file_size(dest)) {
                std::ifstream a(filename, std::ios::binary), b(dest, std::ios::binary);
                using Bytes = std::istreambuf_iterator<char>;
                if (a && b && std::equal(Bytes(a), Bytes(), Bytes(b), Bytes())) return dest;
            }
            throw std::runtime_error("Asset already exists: " + key);
        }
        fs::create_directories(fs::path(dest).parent_path());
        fs::copy_file(filename, dest);
        return dest;
    }

    std::string ResolveAssetFile(const std::string& key, const std::string& filename) {
        if (key.empty() || key == "None") return {};
        try {
            auto path = PrepareAsset(key, filename);
#ifndef __ANDROID__
            // Android opens packaged assets through raylib's file callbacks.
            if (!FileExists(path.c_str())) {
                TraceLog(LOG_WARNING, "Missing asset %s", path.c_str());
                return {};
            }
#endif
            return path;
        } catch (const std::invalid_argument& e) {
            TraceLog(LOG_WARNING, "%s", e.what());
        } catch (const std::runtime_error& e) {
            TraceLog(LOG_WARNING, "Cannot load %s: %s", key.c_str(), e.what());
        }
        return {};
    }

    static std::string Join(const std::string& directory, const std::string& name) {
        return directory.empty() ? name : directory + "/" + name;
    }

    std::string ImportFile(const std::string& source, const std::string& directory) {
        std::string key = LocalKey(source);
        if (key.empty()) key = Join(directory, NameFromPath(source));
        CheckDestination(AssetPath(key));
        if (!fs::is_regular_file(source))
            throw std::runtime_error("Expected an asset file: " + source);
        PrepareAsset(key, source);
        return key;
    }

    std::vector<std::string> ImportFolder(const std::string& source, const std::string& directory) {
        if (source.empty()) throw std::invalid_argument("Expected a folder");
        fs::path root = fs::canonical(source);
        if (!fs::is_directory(root)) throw std::runtime_error("Expected a folder: " + source);
        std::string key = LocalKey(root.string());
        bool local = !key.empty();
        if (!local) key = Join(directory, root.filename().string());
        fs::path dest = AssetPath(key);
        CheckDestination(dest);

        if (!local) {
            auto relative = fs::absolute(dest).lexically_relative(root);
            if ((!relative.empty() && *relative.begin() != "..") || fs::exists(dest))
                throw std::runtime_error("Cannot import folder into " + dest.string());
        }

        std::vector<std::string> keys;
        for (const auto& entry : fs::recursive_directory_iterator(root)) {
            auto relative = entry.path().lexically_relative(root);
            if (entry.is_symlink() || (!entry.is_directory() && !entry.is_regular_file()))
                throw std::runtime_error("Unsupported entry: " + entry.path().string());
            if (entry.is_regular_file()) {
                std::string file = Join(key, relative.generic_string());
                AssetPath(file);
                keys.push_back(file);
            }
        }

        // Copy sidecars too, before any loader can try to resolve a dependency.
        if (!local) {
            fs::create_directories(dest.parent_path());
            fs::copy(root, dest, fs::copy_options::recursive);
        }
        std::sort(keys.begin(), keys.end());
        return keys;
    }
}
