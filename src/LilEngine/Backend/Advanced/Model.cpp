#include "Assets/Model.hpp"
#include "../ModelMaterials.hpp"
#include "GltfImport.hpp"

#include <unordered_map>
#include <r3d/r3d.h>
#include "BackendAccess.hpp"
#include "MeshHelper.hpp"
#include "utils/MathHelper.hpp"

namespace Lil::Assets {
    // manager

    static std::unordered_map<Model, R3D_Model> models;

    void ModelDraw(Model handle, const Vector3& pos, const Quaternion& rot, const Vector3& scale) {
        if (auto* model = Backend::R3DModel(handle))
            R3D_DrawModelEx(*model, pos, rot, scale);
    }
    std::vector<Vector3> ModelVertices(const Model& handle) {
        auto* model = Backend::R3DModel(handle);
        if (!model || !model->meshData) return {};
        std::vector<Vector3> points;
        for (int i = 0; i < model->meshCount; ++i) {
            const auto& mesh = model->meshData[i];
            if (!mesh.vertices) return {};
            for (int j = 0; j < mesh.vertexCount; ++j)
                points.push_back(mesh.vertices[j].position);
        }
        return points;
    }

    BoundingBox ModelAABB(Model handle) {
        auto* model = Backend::R3DModel(handle);
        return model ? model->aabb : BoundingBox{};
    }
    RayCollision ModelRaycast(Model handle, const Ray& ray, const Transform& transform) {
        // Editor picking also visits components whose model is unset or unavailable.
        auto it = models.find(handle);
        if (it == models.end()) return {};
        const auto& model = it->second;
        const Vector3& s = transform.scale;
        const Matrix matScale = MatrixScale(s.x, s.y, s.z);
        float angle;
        const Matrix matRotation = QuaternionToMatrix(transform.rotation);
        const Vector3& p = transform.translation;
        const Matrix matTranslation = MatrixTranslate(p.x, p.y, p.z);
        const Matrix mx = MatrixMultiply(MatrixMultiply(matScale, matRotation), matTranslation);

        // Broad phase: test the ray against the local-space box
        const Matrix inv = MatrixInvert(mx);
        const Vector3 o = Vector3Transform(ray.position, inv);
        const Vector3 d = Vector3Subtract(Vector3Transform(Vector3Add(ray.position, ray.direction), inv), o);
        if (!GetRayCollisionBox(Ray{o, d}, model.aabb).hit) return RayCollision{0};

        return R3D_RaycastModel(ray, model, mx);
    }
    BoundingBox ModelBounds(Model handle) { return ModelAABB(handle); }

    bool ModelExists(Model handle) {
        return models.contains(handle);
    }

    static void StoreModel(Model handle, R3D_Model data, std::vector<int> indices, int sourceCount = -1) {
        if (!data.meshCount || !data.materialCount) {
            TraceLog(LOG_WARNING, "Cannot load model %s", handle.Key().c_str());
            return;
        }
        // The texture manager owns all registered textures, including shared maps.
        if (ModelExists(handle)) R3D_UnloadModel(models.at(handle), false);
        models[handle] = data;
        if (indices.empty()) {
            for (int i = 0; i < data.materialCount; ++i) indices.push_back(i);
        }
        Backend::BindMaterials(handle, indices, data.meshMaterials, data.meshCount, sourceCount);
        Backend::BumpAssetGeneration();
    }

    void ModelAddHeightmap(Model handle, Image heightmap_image, const Vector3& scale) {
        if (!handle.IsSet() || !IsImageValid(heightmap_image)) return;
        StoreModel(handle, HeightmapModel(heightmap_image, scale), {});
    }

    void ModelAdd(Model handle, std::string filename) {
        filename = ResolveAssetFile(handle.Key(), filename);
        if (filename.empty()) return;
        bool gltf = IsFileExtension(filename.c_str(), ".gltf") || IsFileExtension(filename.c_str(), ".glb");
        std::vector<int> indices;
        int sourceCount = -1;
        constexpr auto flags = R3D_IMPORT_RETAIN_MESH_DATA | R3D_IMPORT_OPTIMIZE_MESH;
        R3D_Model data = gltf ? Backend::LoadGltf(filename, flags, indices, sourceCount)
                              : R3D_LoadModelEx(filename.c_str(), flags);
        StoreModel(handle, data, std::move(indices), sourceCount);
    }

    void ModelRemove(Model handle) {
        if (!ModelExists(handle)) return;
        R3D_UnloadModel(models.at(handle), false);
        models.erase(handle);
        ModelSettingsMap().erase(handle);
        Backend::ForgetMaterials(handle);
        Backend::BumpAssetGeneration();
    }

    void MaterialSetAlbedo(R3D_Material& material_data, const AlbedoMap& map) {
        material_data.albedo.color = map.color;

        Texture2D* texture_data = GetTextureData(map.texture_key);
        if (!texture_data) return;
        material_data.albedo.texture = *texture_data;
    }
    void MaterialSetNormal(R3D_Material& material_data, const NormalMap& map) {
        material_data.normal.scale = map.scale;

        Texture2D* texture_data = GetTextureData(map.texture_key);
        if (!texture_data) return;
        material_data.normal.texture = *texture_data;
    }
    void MaterialSetEmission(R3D_Material& material_data, const EmissionMap& map) {
        if (map.texture_key.IsSet()) material_data.emission.color = WHITE;
        material_data.emission.energy = map.energy;

        Texture2D* texture_data = GetTextureData(map.texture_key);
        if (!texture_data) return;
        material_data.emission.texture = *texture_data;
    }
    void MaterialSetOrm(R3D_Material& material_data, const OrmMap& map) {
        material_data.orm.occlusion = map.occlusion;
        material_data.orm.roughness = map.roughness;
        material_data.orm.metalness = map.metalness;
        material_data.orm.specular = map.specular;

        Texture2D* texture_data = GetTextureData(map.texture_key);
        if (!texture_data) return;
        material_data.orm.texture = *texture_data;
    }
    void UnloadAllModels() {
        for (auto& [handle, model] : models) {
            R3D_UnloadModel(model, false);
            Backend::ForgetMaterials(handle);
        }
        models.clear();
        Backend::BumpAssetGeneration();
    }

} // namespace Assets

namespace Lil::Backend {
    void ReadMaterial(const Assets::Model& model, int slot, MaterialSettings& settings, bool importing) {
        ReadMaterialData(model, Assets::models.at(model).materials[slot], settings, importing);
    }

    void ApplyMaterial(const Assets::Model& model, int slot, const MaterialSettings& settings) {
        auto& data = Assets::models.at(model).materials[slot];
        data.uvScale = settings.uvScale;
        data.uvOffset = settings.uvOffset;
        Assets::MaterialSetAlbedo(data, settings.albedo);
        Assets::MaterialSetNormal(data, settings.normal);
        Assets::MaterialSetEmission(data, settings.emission);
        Assets::MaterialSetOrm(data, settings.orm);
    }

    R3D_Model* R3DModel(const Assets::Model& h) {
        auto it = Assets::models.find(h);
        return it == Assets::models.end() ? nullptr : &it->second;
    }
}