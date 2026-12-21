#include "Assets/Model.hpp"
#include "../ModelMaterials.hpp"

#include <unordered_map>
#include <cfloat>
#include <lil3d/lil3d.h>
#include <rlgl.h>
#include "BackendAccess.hpp"
#include "MeshHelper.hpp"
#include "utils/MathHelper.hpp"

namespace Lil::Assets {
    // manager

    static std::unordered_map<Model, LIL3D_Model> models;

    void ModelDraw(Model handle, const Vector3& pos, const Quaternion& rot, const Vector3& scale) {
        if (auto* model = Backend::GetRaylibModel(handle))
            LIL3D_DrawModelPro(*model, Backend::ComposeTransform(pos, rot, scale));
    }
    std::vector<Vector3> ModelVertices(const Model& handle) {
        auto* model = Backend::GetRaylibModel(handle);
        if (!model) return {};
        std::vector<Vector3> points;
        for (int i = 0; i < model->meshCount; ++i) {
            const auto& mesh = model->meshes[i].mesh;
            if (!mesh.vertices) return {};
            for (int j = 0; j < mesh.vertexCount; ++j) {
                const float* p = mesh.vertices + 3*j;
                points.push_back({p[0], p[1], p[2]});
            }
        }
        return points;
    }

    BoundingBox ModelAABB(Model handle) {
        auto* model = Backend::GetRaylibModel(handle);
        return model ? model->aabb : BoundingBox{};
    }
    RayCollision ModelRaycast(Model handle, const Ray& ray, const Transform& transform) {
        // Editor picking also visits components whose model is unset or unavailable.
        auto it = models.find(handle);
        if (it == models.end()) return {};
        const auto& model = it->second;
        const Matrix mx = Backend::ComposeTransform(transform.translation, transform.rotation, transform.scale);

        // Broad phase: test the ray against the local-space box
        const Matrix inv = MatrixInvert(mx);
        const Vector3 o = Vector3Transform(ray.position, inv);
        const Vector3 d = Vector3Subtract(Vector3Transform(Vector3Add(ray.position, ray.direction), inv), o);
        if (!GetRayCollisionBox(Ray{o, d}, model.aabb).hit) return RayCollision{0};

        RayCollision best = {};
        best.distance = FLT_MAX;
        for (int i = 0; i < model.meshCount; i++) {
            RayCollision hit = GetRayCollisionMesh(ray, model.meshes[i].mesh, mx);
            if (hit.hit && hit.distance < best.distance) best = hit;
        }
        if (!best.hit) best = RayCollision{};
        return best;
    }
    BoundingBox ModelBounds(Model handle) { return ModelAABB(handle); }

    // lil3d does not infer transparency from the asset. r3d treated materials as opaque unless the
    // asset asked otherwise, and raylib does not expose glTF alphaMode, so be conservative:
    //  - a texture whose alpha is clearly a cutout mask (a real share of fully transparent texels,
    //    and almost no semi-transparent ones, e.g. foliage) -> alpha test, double-sided
    //  - material colour alpha < 255                         -> alpha blending
    //  - anything else (including textures with stray / soft alpha, e.g. characters) -> opaque
    enum class AlphaKind { Opaque, Cutout, Blend };
    static std::unordered_map<unsigned int, AlphaKind> s_alpha_cache;   // by GL texture id

    static AlphaKind ScanTextureAlpha(const Texture2D& tex) {
        if (tex.id == 0 || tex.id == rlGetTextureIdDefault()) return AlphaKind::Opaque;
        switch (tex.format) {   // formats without an alpha channel
            case PIXELFORMAT_UNCOMPRESSED_GRAYSCALE:
            case PIXELFORMAT_UNCOMPRESSED_R5G6B5:
            case PIXELFORMAT_UNCOMPRESSED_R8G8B8:
            case PIXELFORMAT_UNCOMPRESSED_R32:
            case PIXELFORMAT_UNCOMPRESSED_R32G32B32:
            case PIXELFORMAT_UNCOMPRESSED_R16:
            case PIXELFORMAT_UNCOMPRESSED_R16G16B16:
                return AlphaKind::Opaque;
            default: break;
        }
        auto it = s_alpha_cache.find(tex.id);
        if (it != s_alpha_cache.end()) return it->second;

        AlphaKind kind = AlphaKind::Opaque;
        Image img = LoadImageFromTexture(tex);
        if (img.data) {
            ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            const unsigned char* p = static_cast<const unsigned char*>(img.data);
            const size_t n = size_t(img.width) * size_t(img.height);
            size_t clear = 0, soft = 0;
            for (size_t i = 0; i < n; i++) {
                unsigned char a = p[i * 4 + 3];
                if (a <= 5) clear++;
                else if (a < 250) soft++;
            }
            // mask-like: >= 5% fully transparent, and the semi-transparent texels are a small
            // minority of the non-opaque ones (anti-aliased edges only)
            if (clear * 100 >= n * 5 && soft * 4 <= clear) kind = AlphaKind::Cutout;
            UnloadImage(img);
        }
        s_alpha_cache[tex.id] = kind;
        return kind;
    }

    static void MaterialUpdateTransparency(LIL3D_Material& m) {
        AlphaKind kind = ScanTextureAlpha(m.albedo.texture);
        if (m.albedo.color.a < 255) kind = AlphaKind::Blend;

        m.alphaCutoff = 0.0f;
        m.blendMode   = LIL3D_BLEND_OPAQUE;
        m.cullMode    = LIL3D_CULL_BACK;
        if (kind == AlphaKind::Cutout)     { m.alphaCutoff = 0.5f; m.cullMode = LIL3D_CULL_NONE; }
        else if (kind == AlphaKind::Blend) { m.blendMode = LIL3D_BLEND_ALPHA; }
    }

    bool ModelExists(Model handle) {
        return models.contains(handle);
    }

    static void StoreModel(Model handle, LIL3D_Model data, std::vector<int> indices, int sourceCount = -1) {
        if (!data.meshCount || !data.materialCount) {
            TraceLog(LOG_WARNING, "Cannot load model %s", handle.Key().c_str());
            return;
        }
        // The texture manager owns all registered textures, including shared maps.
        if (ModelExists(handle)) LIL3D_UnloadModel(models.at(handle), false);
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
        LIL3D_Model data = LIL3D_LoadModel(filename.c_str());
        if (gltf) {
            // Raylib reserves slot zero for primitives without a material.
            sourceCount = data.materialCount - 1;
            for (int i = 0; i < data.materialCount; ++i) indices.push_back(i - 1);
        }
        s_alpha_cache.clear();
        for (int i = 0; i < data.materialCount; ++i) MaterialUpdateTransparency(data.materials[i]);
        StoreModel(handle, data, std::move(indices), sourceCount);
    }

    void ModelRemove(Model handle) {
        if (!ModelExists(handle)) return;
        LIL3D_UnloadModel(models.at(handle), false);
        models.erase(handle);
        ModelSettingsMap().erase(handle);
        Backend::ForgetMaterials(handle);
        Backend::BumpAssetGeneration();
    }

    void MaterialSetAlbedo(LIL3D_Material& material_data, const AlbedoMap& map) {
        material_data.albedo.color = map.color;

        if (Texture2D* texture_data = GetTextureData(map.texture_key))
            material_data.albedo.texture = *texture_data;
        MaterialUpdateTransparency(material_data);
    }
    void MaterialSetNormal(LIL3D_Material&, const NormalMap&) {}   // unsupported
    void MaterialSetEmission(LIL3D_Material& material_data, const EmissionMap& map) {
        // Only the energy is applied; the emission colour stays black (no emission
        // texture support, so a white colour would make the whole surface glow).
        material_data.emission.energy = map.energy;
    }
    void MaterialSetOrm(LIL3D_Material& material_data, const OrmMap& map) {
        material_data.orm.occlusion = map.occlusion;
        material_data.orm.roughness = map.roughness;
        material_data.orm.metalness = map.metalness;
        // map.specular: unsupported

        Texture2D* texture_data = GetTextureData(map.texture_key);
        if (!texture_data) return;
        material_data.orm.texture = *texture_data;
    }
    void UnloadAllModels() {
        for (auto& [handle, model] : models) {
            LIL3D_UnloadModel(model, false);
            Backend::ForgetMaterials(handle);
        }
        models.clear();
        s_alpha_cache.clear();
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

    LIL3D_Model* GetRaylibModel(const Assets::Model& h) {
        auto it = Assets::models.find(h);
        return it == Assets::models.end() ? nullptr : &it->second;
    }
}