#pragma once

#include "Assets/Model.hpp"

namespace Lil::Backend {
    // The backend only deals with native material slots. The manager binds them
    // to source indices once, when a model is loaded.
    void BindMaterials(const Assets::Model& model, const std::vector<int>& indices,
                       const int* meshMaterials, int meshCount, int gltfMaterialCount);
    void ForgetMaterials(const Assets::Model& model);

    Assets::Texture RegisterTexture(const Assets::Model& model, int source, const char* role, Texture2D texture);
    void ReadMaterial(const Assets::Model& model, int slot, MaterialSettings& settings, bool importing);
    void ApplyMaterial(const Assets::Model& model, int slot, const MaterialSettings& settings);

    template<class Material>
    void ReadMaterialData(const Assets::Model& model, const Material& data,
                          MaterialSettings& settings, bool importing) {
        auto texture = [&](Assets::Texture& key, const char* role, Texture2D tex) {
            if (importing) key = RegisterTexture(model, settings.source_index, role, tex);
            else {
                auto* current = Assets::GetTextureData(key);
                if (!current || current->id != tex.id) key = Assets::HandleFromTextureData(tex);
            }
        };
        settings.uvOffset = data.uvOffset;
        settings.uvScale = data.uvScale;
        settings.albedo.color = data.albedo.color;
        texture(settings.albedo.texture_key, "albedo", data.albedo.texture);
        texture(settings.orm.texture_key, "orm", data.orm.texture);
        settings.orm.occlusion = data.orm.occlusion;
        settings.orm.roughness = data.orm.roughness;
        settings.orm.metalness = data.orm.metalness;
        settings.emission.energy = data.emission.energy;
        // Only update channels exposed by the native material. The others
        // keep their saved values when refreshed on the basic backend.
        if constexpr (requires { data.normal.texture; }) {
            settings.orm.specular = data.orm.specular;
            texture(settings.normal.texture_key, "normal", data.normal.texture);
            settings.normal.scale = data.normal.scale;
            texture(settings.emission.texture_key, "emission", data.emission.texture);
        }
    }
}
