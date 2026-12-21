#include "Components/ParticleEmitterComponent.hpp"
#include "Components/TextureParticleEmitterComponent.hpp"
#include "Render/Frame.hpp"
#include "Render/Texture3D.hpp"
#include "BackendAccess.hpp"
#include <sstream>
#include <stdexcept>

namespace Render = Lil::Render;
namespace Assets = Lil::Assets;

static void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main() {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    Render::InitWindow(128, 128, "3D textures");
    auto target = LoadRenderTexture(128, 128);
    Camera3D camera = {{0, 0, 4}, {}, {0, 1, 0}, 53.13f, CAMERA_PERSPECTIVE};
    auto frame = [&](auto draw) {
        BeginDrawing();
        Render::BeginView(camera, {}, &target);
        Render::BeginScene();
        draw();
        Render::EndScene();
        Render::EndView();
        EndDrawing();
        Image frame = LoadImageFromTexture(target.texture);
        ImageFlipVertical(&frame);
        return frame;
    };

    auto pixels = GenImageColor(4, 4, WHITE);
    ImageDrawPixel(&pixels, 0, 0, BLACK);
    auto texture = LoadTextureFromImage(pixels);
    UnloadImage(pixels);
    Assets::Texture key = "Gen_test";
    Assets::TextureAdd(key, texture);

    Image image = frame([&] {
        Transform t = TRANSFORM_EMPTY;
        t.translation = {-1, 1, 0};
        Render::DrawTexture3D(key, t, RED);
        t.translation.x = 1;
        Render::DrawBillboard3D(key, t, GREEN);
        InstanceInfo row[] = {
            {{-1, -1, 0}, QuaternionIdentity(), {1, 1, 1}, BLUE},
            {{ 1, -1, 0}, QuaternionIdentity(), {1, 1, 1}, YELLOW}
        };
        Render::DrawTexture3DInstanced(key, row);
        Render::DrawBillboard3DInstanced("None", row);
        Render::DrawTexture3DInstanced(key, {});
    });
    Check(ColorIsEqual(GetImageColor(image, 20, 20), BLACK), "texture UV origin");
    Check(ColorIsEqual(GetImageColor(image, 32, 32), RED), "transformed quad");
    Check(ColorIsEqual(GetImageColor(image, 96, 32), GREEN), "billboard");
    Check(ColorIsEqual(GetImageColor(image, 32, 96), BLUE), "instance 1");
    Check(ColorIsEqual(GetImageColor(image, 96, 96), YELLOW), "instance 2");
    UnloadImage(image);

    image = frame([&] {
        InstanceInfo markers[] = {
            {{0, 0, 0}, QuaternionFromAxisAngle({0, 0, 1}, PI/2), {1, 1, 1}, {255, 0, 0, 128}},
            {{0, 0, -1}, QuaternionIdentity(), {2, 2, 1}, {0, 0, 255, 255}}
        };
        Render::DrawBillboard3DInstanced(key, markers);
    });
    Color overlap = GetImageColor(image, 64, 64);
    Check(overlap.r >= 126 && overlap.b >= 126, "back-to-front blending");
    Check(GetImageColor(image, 52, 76).r == 0, "billboard spin");
    UnloadImage(image);

    TextureParticleEmitterComponent emitter;
    emitter.SetTexture(key);
    emitter.m_spawn_rate = 0;
    emitter.m_lifetime_min = emitter.m_lifetime_max = 0.2f;
    emitter.m_initial_velocity = emitter.m_velocity_random = emitter.m_gravity = {};
    emitter.m_size_start = emitter.m_size_end = 1;
    emitter.Burst(1);
    emitter.Pause();
    camera.position = {4, 0, 0};
    image = frame([&] { emitter.Draw(); });
    Check(GetImageColor(image, 64, 64).r == 255, "paused billboard did not turn with camera");
    UnloadImage(image);
    emitter.Play();
    emitter.Tick(0.1f);
    image = frame([&] { emitter.Draw(); });
    auto faded = GetImageColor(image, 64, 64);
    Check(faded.r >= 125 && faded.r < 240, "particle fade");
    UnloadImage(image);

    // An opaque cube in front of the billboard must still occlude it.
#ifdef TEST_R3D
    auto cube = R3D_GenMeshCube(1, 1, 1);
    image = frame([&] {
        R3D_DrawMesh(cube, R3D_GetDefaultMaterial(), {1, 0, 0}, 1);
#else
    auto cube = LIL3D_GenMeshCube(1, 1, 1);
    image = frame([&] {
        LIL3D_DrawMesh(cube, LIL3D_GetDefaultMaterial(), {1, 0, 0}, 1);
#endif
        Render::DrawBillboard3D(key, TRANSFORM_EMPTY, MAGENTA);
    });
    Check(!ColorIsEqual(GetImageColor(image, 64, 64), MAGENTA), "scene depth lost");
    UnloadImage(image);
#ifdef TEST_R3D
    R3D_UnloadMesh(cube);
#else
    LIL3D_UnloadMesh(cube);
#endif

    ParticleEmitterComponent model;
    model.SetModel("ball.glb");
    model.m_spawn_rate = 17;
    std::stringstream json;
    { ArchiveOut out(json); out(model, emitter); }
    ParticleEmitterComponent restored;
    TextureParticleEmitterComponent particles;
    { ArchiveIn in(json); in(restored, particles); }
    Check(restored.ModelKey() == model.ModelKey() && restored.m_spawn_rate == 17, "model emitter archive");
    Check(particles.TextureKey() == key && particles.m_spawn_rate == 0, "texture emitter archive");
    Check(particles.GetTypeInfo().IsA<Component>() && particles.GetTypeInfo().Fields().size() >= 25, "editor fields");
    Assets::Unload();
    UnloadRenderTexture(target);
    Render::CloseWindow();
}
