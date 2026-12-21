#include "Assets/Model.hpp"
#include "../Backend/ModelMaterials.hpp"
#include <rlgl.h>

namespace Lil::Assets {
    static std::unordered_map<Model, ModelSettings> model_settings;
    struct ModelBinding {
        std::map<int, int> slots;
        uint64_t revision = 0;
    };
    static std::unordered_map<Model, ModelBinding> bindings;

    uint64_t ModelRevision(const Model& handle) {
        auto it = bindings.find(handle);
        return it == bindings.end() ? 0 : it->second.revision;
    }

    std::unordered_map<Model, ModelSettings>& ModelSettingsMap() {
        return model_settings;
    }

    bool ModelSettingsExists(Model handle) {
        return model_settings.contains(handle);
    }

    ModelSettings* GetModelSettings(Model handle) {
        auto it = model_settings.find(handle);
        return it == model_settings.end() ? nullptr : &it->second;
    }

    void ModelAdd(std::string filename) {
        ModelAdd(AssetKey(filename), filename);
    }

    void ApplyModelSettings(Model handle) {
        auto model = bindings.find(handle);
        auto* saved = GetModelSettings(handle);
        if (!saved || model == bindings.end()) return;
        for (const auto& settings : saved->material_settings) {
            auto slot = model->second.slots.find(settings.source_index);
            if (slot != model->second.slots.end()) Backend::ApplyMaterial(handle, slot->second, settings);
        }
    }

    void ApplyAllModelSettings() {
        for (auto& [handle, _] : model_settings) ApplyModelSettings(handle);
    }

    void UpdateAllModelSettings() {
        for (auto& [handle, settings] : model_settings) {
            auto model = bindings.find(handle);
            if (model == bindings.end()) continue;
            for (auto& material : settings.material_settings) {
                auto slot = model->second.slots.find(material.source_index);
                if (slot != model->second.slots.end())
                    Backend::ReadMaterial(handle, slot->second, material, false);
            }
        }
    }
}

namespace Lil::Backend {
    using namespace Assets;

    Assets::Texture RegisterTexture(const Assets::Model& model, int source, const char* role, Texture2D texture) {
        if (!texture.id || texture.id == rlGetTextureIdDefault()) return {};
        Assets::Texture key("Gen_" + std::to_string(source) + "_" + role + "_" + model.Key());
        TextureAdd(key, texture);
        ApplyTextureSettings(key);
        return key;
    }

    // Older scenes stored the entire raylib array (including its leading
    // default) or the compact r3d array. Their texture ordinals were local
    // to that loader, so recover each embedded map from its original role.
    static void MigrateTexture(Assets::Texture& key, const Assets::Texture& replacement, const std::string& model) {
        if (!IsAssetGenerated(key.Key()) || !key.Key().ends_with("_" + model)) return;
        auto& settings = TextureSettingsMap();
        if (auto it = settings.find(key); it != settings.end() && replacement.IsSet()) {
            settings.insert_or_assign(replacement, it->second);
            ApplyTextureSettings(replacement);
        }
        key = replacement;
    }

    void BindMaterials(const Assets::Model& model, const std::vector<int>& indices,
                       const int* meshMaterials, int meshCount, int gltfMaterialCount) {
        static uint64_t revision = 0;
        auto& binding = Assets::bindings[model];
        binding.revision = ++revision;
        auto& slots = binding.slots;
        slots.clear();
        std::set<int> used;
        for (int i = 0; i < meshCount; ++i) {
            int slot = meshMaterials[i];
            if (slot >= 0 && slot < int(indices.size())) used.insert(slot);
        }
        std::map<int, MaterialSettings> defaults;
        for (int slot = 0; slot < int(indices.size()); ++slot) {
            int source = indices[slot];
            MaterialSettings material;
            material.source_index = source;
            ReadMaterial(model, slot, material, true);
            if (!used.contains(slot)) continue;
            slots[source] = slot;
            defaults[source] = material;
        }

        auto& saved = ModelSettingsMap()[model].material_settings;
        if (!saved.empty() && saved.front().source_index == MaterialSettings::Legacy) {
            bool leadingDefault = gltfMaterialCount >= 0 && int(saved.size()) == gltfMaterialCount + 1;
            auto compact = used.begin();
            int index = 0;
            for (auto& material : saved) {
                int source = leadingDefault ? index - 1 : index;
                if (!leadingDefault && compact != used.end()) source = indices[*compact++];
                ++index;
                auto it = defaults.find(source);
                if (it == defaults.end()) continue;
                material.source_index = source;
                MigrateTexture(material.albedo.texture_key, it->second.albedo.texture_key, model.Key());
                MigrateTexture(material.normal.texture_key, it->second.normal.texture_key, model.Key());
                MigrateTexture(material.emission.texture_key, it->second.emission.texture_key, model.Key());
                MigrateTexture(material.orm.texture_key, it->second.orm.texture_key, model.Key());
            }
            saved.remove_if([](const auto& m) { return m.source_index == MaterialSettings::Legacy; });
        }

        // Preserve settings absent on this backend. Newly seen surfaces retain
        // their imported defaults, even if another backend had fewer materials.
        for (const auto& material : saved) defaults.erase(material.source_index);
        for (auto& [_, material] : defaults) saved.push_back(material);
        saved.sort([](const auto& a, const auto& b) { return a.source_index < b.source_index; });
        ApplyModelSettings(model);
    }

    void ForgetMaterials(const Assets::Model& model) {
        Assets::bindings.erase(model);
    }
}
