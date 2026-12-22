// The game code
// includes LilEngine, and optionally LilEditor

#include "Character.hpp"
#include "Heightmap.hpp"
#include "Vehicle.hpp"
#include "Components/DecalComponent.hpp"
#include "Components/LightComponent.hpp"
#include "Components/AnimatedModelComponent.hpp"
#include "Components/InstancedModelComponent.hpp"
#include "Components/ParticleEmitterComponent.hpp"
#include "Components/TextureParticleEmitterComponent.hpp"

#include "LilEngine.hpp"
#include "LilEditor.hpp"

constexpr int target_fps = 120;
constexpr float dt = 1.0f / float(target_fps);

static Camera camera = {
    .position = (Vector3){ 10.0f,10.0f, 10.0f },  // Camera position
    .target = (Vector3){ 0.0f, 0.0f, 0.0f },      // Camera looking at point
    .up = (Vector3){ 0.0f, 1.0f, 0.0f },          // Camera up vector (rotation towards target)
    .fovy = 60.0f,                                // Camera field-of-view Y
    .projection = CAMERA_PERSPECTIVE              // Camera mode type
};

void DrawGame() {
    Lil::Render::BeginView(camera, {0, 0, 0, 0}, nullptr);
    Lil::Render::BeginScene();
    Lil::World().Draw();
    Lil::Render::EndScene();
    Lil::Render::EndView();
}

int main() {
    Lil::Render::InitWindow(1920, 1080, "game");
    SetTraceLogLevel(LOG_ALL);
    DisableCursor();
    SetWindowState(FLAG_WINDOW_RESIZABLE);

    Lil::Engine().Get().Init();

    Lil::Editor::Get().Init();

    bool editor = true;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_I)) editor = !editor;
        if (editor) {
            Lil::Editor::Get().Update(GetFrameTime(), dt);
            BeginDrawing();
            Lil::Editor::Get().Draw();
            EndDrawing();
        }
        else {
            UpdateCamera(&camera, CAMERA_FREE);
            Lil::Engine::Get().Update(GetFrameTime(), dt);

            BeginDrawing();
                ClearBackground(RAYBLACK);
                DrawGame();
                DrawFPS(100, 100);
            EndDrawing();
        }      
    }

    Lil::Editor::Get().Close();
    Lil::World().Clear();
    Lil::Assets::Unload();
    Lil::Render::CloseWindow();

    return 0;
}