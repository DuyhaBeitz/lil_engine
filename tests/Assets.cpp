#include "Assets.hpp"
#include "BackendAccess.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace Assets = Lil::Assets;

static void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static const std::string model = "vehicles/pack/parts/test.gltf";

static void ImportPack() {
    Check(!fs::exists("assets") && !fs::exists("pack") && !fs::exists("scene.json"), "run save in an empty directory");
    fs::create_directories("pack/parts");
    fs::create_directories("pack/empty");
    std::ofstream("pack/manifest.json") << "{}";
    std::ofstream("pack/test.bin") << "sidecar";
    float vertices[] = {0,0,0, 1,0,0, 0,1,0};
    std::ofstream("pack/parts/test.bin", std::ios::binary).write((char*)vertices, sizeof(vertices));
    Image image = GenImageColor(4, 4, WHITE);
    ExportImage(image, "pack/parts/test.png");
    UnloadImage(image);

    // Two indistinguishable materials in reverse order, one unused, and an
    // external buffer. Both active materials sample the same texture.
    std::ofstream("pack/parts/test.gltf") << R"({
        "asset":{"version":"2.0"},
        "buffers":[{"uri":"test.bin","byteLength":36}],
        "bufferViews":[{"buffer":0,"byteLength":36}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],
        "images":[{"uri":"test.png"}],"textures":[{"source":0}],
        "materials":[
            {"name":"paint","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}},
            {},
            {"name":"paint","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}
        ],
        "meshes":[{"primitives":[
            {"attributes":{"POSITION":0},"material":2},
            {"attributes":{"POSITION":0},"material":0}
        ]}],
        "nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0
    })";

    Assets::CreateDirectory("vehicles");
    auto keys = Assets::ImportFolder("pack", "vehicles");
    Check(keys.size() == 5 && fs::is_directory("assets/vehicles/pack/empty"), "incomplete pack");
    Check(fs::file_size("assets/vehicles/pack/manifest.json") == 2, "missing manifest");
    Check(fs::file_size("assets/vehicles/pack/test.bin") == 7, "flattened buffer");
    Check(Assets::AssetKey(fs::absolute("assets/" + model).string()) == model, "absolute path");
    Check(Assets::AssetKey("assets\\vehicles\\pack\\parts\\test.gltf") == model, "path separators");
    Check(Assets::ImportFile("pack/parts/test.png", "ui/icons") == "ui/icons/test.png", "single file");
    Check(Assets::ImportFile("assets/ui/icons/test.png") == "ui/icons/test.png", "in-place import");
    for (auto path : {"../outside", "a/../../outside", "/abs", "C:/file", "Gen_reserved"}) {
        bool rejected = false;
        try { Assets::CreateDirectory(path); } catch (const std::invalid_argument&) { rejected = true; }
        Check(rejected, "unsafe path");
    }
    Check(Assets::ImportFile("pack/parts/test.png", "ui/icons") == "ui/icons/test.png", "repeat import");
    std::ofstream("pack/test.png") << "different";
    bool rejected = false;
    try { Assets::ImportFile("pack/test.png", "ui/icons"); }
    catch (const std::exception&) { rejected = true; }
    Check(rejected && fs::file_size("assets/ui/icons/test.png") != 9, "silent overwrite");
    Check(Assets::ImportFolder("assets/vehicles/pack") == keys, "in-place pack");
    rejected = false;
    try { Assets::ImportFolder("pack", "vehicles"); }
    catch (const std::exception&) { rejected = true; }
    Check(rejected, "folder overwrite");
}

static void Save() {
    ImportPack();
    Assets::TextureAdd("assets/ui/icons/test.png");
    Assets::ModelAdd("assets/" + model);
    auto* settings = Assets::GetModelSettings(model);
    Check(settings && settings->material_settings.size() == 2, "expected two source materials");
    Check(settings->Material(0)->source_index == 0 && settings->Material(1)->source_index == 2, "source order");
    settings->Material(0)->albedo.color = RED;
    settings->Material(1)->albedo.color = BLUE;
    settings->Material(1)->albedo.texture_key = "ui/icons/test.png";
    settings->material_settings.reverse(); // never depend on archive order
    std::ofstream out("scene.json");
    ArchiveOut ar(out);
    Assets::save_assets(ar);
}

static void Load() {
    std::ifstream in("scene.json");
    ArchiveIn ar(in);
    Assets::load_assets(ar);
#ifdef TEST_R3D
    auto* data = Lil::Backend::R3DModel(model);
#else
    auto* data = Lil::Backend::GetRaylibModel(model);
#endif
    Check(data && data->meshCount == 2, "model reload");
    auto& first = data->materials[data->meshMaterials[0]].albedo;
    auto& second = data->materials[data->meshMaterials[1]].albedo;
    Check(first.color.b == BLUE.b && second.color.r == RED.r, "wrong surface");
    auto* override = Assets::GetTextureData("ui/icons/test.png");
    auto* embedded = Assets::GetTextureData("Gen_0_albedo_" + model);
    Check(override && first.texture.id == override->id, "lost texture override");
    Check(embedded && second.texture.id == embedded->id, "wrong embedded texture");
}

int main(int argc, char** argv) {
    Check(argc == 2, "expected save, load or legacy");
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320, 240, "Assets");
#ifdef TEST_R3D
    R3D_Init(320, 240);
#else
    LIL3D_Init(320, 240);
#endif
    if (std::string(argv[1]) == "save") Save();
    else if (std::string(argv[1]) == "load") Load();
    else {
        Check(std::string(argv[1]) == "legacy", "unknown command");
        std::ifstream in("scene1.json");
        ArchiveIn ar(in);
        Assets::load_assets(ar);
        Check(Assets::AnimationLibExists("cop.glb"), "legacy animation library");
        auto* tree = Assets::GetModelSettings("tree1.glb");
        Check(tree && tree->material_settings.size() == 2, "legacy raylib default");
        Check(tree->Material(1)->source_index == 1, "legacy material index");
        Check(Assets::TextureExists(tree->Material(1)->albedo.texture_key), "legacy embedded texture");
        Check(Assets::ModelExists("palm_tree_realistic.glb"), "legacy compact material array");
    }
    Assets::Unload();
#ifdef TEST_R3D
    R3D_Close();
#else
    LIL3D_Close();
#endif
    CloseWindow();
}
