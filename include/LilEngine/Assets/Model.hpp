#pragma once

#include <raylib.h>
#include <vector>
#include "AssetRef.hpp"
#include "Paths.hpp"
#include "Material.hpp"
#include "Reflection.hpp"
#include "Serialization.hpp"
#include "utils/NameHelper.hpp"

struct ModelSettings : Reflectable {
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()
    std::list<MaterialSettings> material_settings;
    MaterialSettings* Material(int i) {
        if (i < 0 || static_cast<size_t>(i) >= material_settings.size())
            return nullptr;
        auto it = std::next(material_settings.begin(), i);
        return &(*it);
    }
    const MaterialSettings* Material(int i) const {
        if (i < 0 || static_cast<size_t>(i) >= material_settings.size())
            return nullptr;
        auto it = std::next(material_settings.begin(), i);
        return &(*it);
    }
};
LIL_REFLECT_EX(std::list<MaterialSettings>, bases<>, std_list_MaterialSettings)
LIL_REFLECT(ModelSettings, bases<>,
    field(material_settings, ContainerNoAddAttribute{}, ContainerNoEraseAttribute{})
)
LIL_SER_BEGIN(ModelSettings)
LIL_SER_FIELD(material_settings)
LIL_SER_END()

namespace Lil::Assets {
    // manager
    class Model : public AssetRef, public Reflectable {
    public:
        LIL_REFLECTABLE()
        using AssetRef::AssetRef;
    };
} // namespace Lil::Assets

LIL_REFLECT_EX(Lil::Assets::Model, bases<>, Lil_Assets_Model)
LIL_ASSET_REF_HASH(Lil::Assets::Model)

namespace Lil::Assets {
    std::unordered_map<Model, ModelSettings>& ModelSettingsMap();

    void ModelDraw(Model handle, const Vector3& pos, const Quaternion& rot, const Vector3& scale);
    BoundingBox ModelAABB(Model handle);
    RayCollision ModelRaycast(Model handle, const Ray& ray, const Transform& transform);
    BoundingBox ModelBounds(Model handle);

    // All meshes in model space, before animation. Unloaded models have revision zero.
    std::vector<Vector3> ModelVertices(const Model& handle);
    uint64_t ModelRevision(const Model& handle);

    ModelSettings* GetModelSettings(Model handle);
    bool ModelExists(Model handle);
    bool ModelSettingsExists(Model handle);
    void ModelAddHeightmap(Model handle, Image heightmap_image, const Vector3& scale);
    void ModelAdd(Model handle, std::string filename);
    void ModelAdd(std::string filename);
    void ModelRemove(Model handle);

    void UpdateAllModelSettings();
    void ApplyModelSettings(Model handle);
    void ApplyAllModelSettings();

    template <class Archive>
    void save_models( Archive & ar ) {
        auto& model_settings = ModelSettingsMap();
        LIL_SER_FIELD(model_settings);
    }
        
    template <class Archive>
    void load_models( Archive & ar ) {
        auto& model_settings = ModelSettingsMap();
        LIL_SER_FIELD(model_settings);
        for (auto& [handle, settings] : ModelSettingsMap()) {
            if (!handle.IsSet() || IsAssetGenerated(handle.Key())) continue;
            ModelAdd(handle, AssetPath(handle.Key()));
        }
        ApplyAllModelSettings();
    }

    void UnloadAllModels();
} // namespace Lil::Assets