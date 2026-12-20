#include "GltfImport.hpp"
#include "utils/FileHelper.hpp"

#include <assimp/DefaultIOSystem.h>
#include <assimp/Importer.hpp>
#include <assimp/MemoryIOWrapper.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <cereal/external/rapidjson/document.h>
#include <cereal/external/rapidjson/writer.h>
#include <charconv>
#include <cstring>

namespace {
    // Only replace the main file. Assimp must still resolve .bin and image URIs
    // relative to the original path.
    class GltfFiles : public Assimp::IOSystem {
        Assimp::DefaultIOSystem files;
        std::string path;
        std::string data;

    public:
        GltfFiles(const std::string& path, std::string data) : path(path), data(std::move(data)) {}

        bool Exists(const char* name) const override { return files.Exists(name); }
        char getOsSeparator() const override { return files.getOsSeparator(); }
        Assimp::IOStream* Open(const char* name, const char* mode) override {
            if (path == name)
                return new Assimp::MemoryIOStream(reinterpret_cast<const uint8_t*>(data.data()), data.size());
            return files.Open(name, mode);
        }
        void Close(Assimp::IOStream* stream) override { delete stream; }
    };

    // Assimp drops unused glTF materials and may reorder even named ones.
    // Tag a private copy by source index. Names in the original can be absent
    // or repeated, and the source file must remain byte-for-byte unchanged.
    int TagMaterials(std::string& data) {
        const bool binary = data.starts_with("glTF");
        size_t offset = 0;
        uint32_t length = data.size();
        if (binary) {
            if (data.size() < 20 || data.compare(16, 4, "JSON") != 0) return -1;
            offset = 20;
            std::memcpy(&length, data.data() + 12, 4);
            if (length > data.size() - offset) return -1;
        }

        rapidjson::Document doc;
        doc.Parse(data.data() + offset, length);
        if (!doc.IsObject()) return -1;
        if (!doc.HasMember("materials")) return 0;
        auto& materials = doc["materials"];
        if (!materials.IsArray()) return -1;
        int count = 0;
        for (auto& material : materials.GetArray()) {
            if (!material.IsObject()) return -1;
            material.RemoveMember("name");
            auto name = std::to_string(count++);
            material.AddMember("name", rapidjson::Value(name.c_str(), doc.GetAllocator()), doc.GetAllocator());
        }

        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
        doc.Accept(writer);
        std::string json(buffer.GetString(), buffer.GetSize());
        if (binary) while (json.size() % 4) json += ' ';
        data.replace(offset, length, json);
        if (binary) {
            uint32_t total = data.size();
            uint32_t chunk = json.size();
            std::memcpy(data.data() + 8, &total, 4);
            std::memcpy(data.data() + 12, &chunk, 4);
        }
        return count;
    }
}

R3D_Model Lil::Backend::LoadGltf(const std::string& path, R3D_ImportFlags flags,
                                std::vector<int>& indices, int& materialCount) {
    if (!FileExists(path.c_str())) return {};
    std::string data;
    try {
        data = ReadFile(path);
    } catch (const std::runtime_error& e) {
        TraceLog(LOG_WARNING, "%s", e.what());
        return {};
    }
    materialCount = TagMaterials(data);
    if (materialCount < 0) return {};

    Assimp::Importer importer;
    importer.SetIOHandler(new GltfFiles(path, std::move(data)));
    auto steps = R3D_GetAssimpFlags(flags) & ~aiProcess_RemoveRedundantMaterials;
    const aiScene* scene = importer.ReadFile(path, steps);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        TraceLog(LOG_WARNING, "Failed to import %s: %s", path.c_str(), importer.GetErrorString());
        return {};
    }

    for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
        aiString name = scene->mMaterials[i]->GetName();
        int index = -1; // Assimp's synthesized default
        std::from_chars(name.data, name.data + name.length, index);
        indices.push_back(index);
    }
    return R3D_LoadModelFromScene(scene, path.c_str(), flags);
}
