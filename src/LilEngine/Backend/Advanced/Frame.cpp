#include "Render/Frame.hpp"
#include "Render/Texture3D.hpp"
#include "../../Render/TexturePass.hpp"
#include <r3d/r3d.h>
#include <rlgl.h>
#include <algorithm>

namespace Lil::Render {
    ::Camera3D* s_camera = nullptr;
    ::Rectangle s_viewport;
    ::RenderTexture* s_target = nullptr;

    void InitWindow(int width, int height, std::string title) {
        ::InitWindow(width, height, title.c_str());
        R3D_Init(GetScreenWidth(), GetScreenHeight());
        InitAudioDevice();
    }

    void CloseWindow() {
        UnloadTexturePass();
        R3D_Close();
        CloseAudioDevice();
        ::CloseWindow();
    }

    void SetResolution(int width, int height) {
        R3D_SetResolution(width, height);
    }

    void BeginView(::Camera3D &camera, ::Rectangle viewport, ::RenderTexture *target) {
        s_camera = &camera;
        s_viewport = viewport;
        s_target = target;
    }

    void BeginScene() {
        if (!s_camera) return;
        BeginTexturePass(*s_camera);
        R3D_View view = {
            .camera = R3D_CameraFromRL(*s_camera),
            .target = (s_target != nullptr) ? *s_target : RenderTexture{0},
            .viewport = s_viewport
        };
        R3D_BeginPro(view);
    }

    void DrawDecal(const Assets::Texture& key, const Transform& t) {
        const auto* texture = Assets::GetTextureData(key);
        if (!texture || !texture->id || !t.scale.x || !t.scale.y || !t.scale.z) return;

        R3D_Decal decal = R3D_DECAL_BASE;
        decal.albedo.texture = *texture;
        R3D_DrawDecalEx(decal, t.translation, t.rotation, t.scale);
    }

    void EndScene() {
        if (!s_camera) return;
        R3D_End();
        EndTexturePass();
    }

    void BeginOverlay() {
        if (!s_camera) return;
        if (s_target != nullptr) BeginTextureMode(*s_target);
        BeginMode3D(*s_camera);

        // Use the same projection and destination rectangle as the scene depth.
        Matrix projection = R3D_GetMatrixProjection();
        rlSetMatrixProjection(projection);
        Rectangle rect = s_viewport;
        if (rect.width <= 0 || rect.height <= 0) {
            rect = {0, 0, float(s_target ? s_target->texture.width : GetRenderWidth()),
                         float(s_target ? s_target->texture.height : GetRenderHeight())};
        }
        if (R3D_GetAspectMode() == R3D_ASPECT_KEEP) {
            float aspect = projection.m5 / projection.m0;
            float width = std::min(rect.width, rect.height * aspect);
            float height = std::min(rect.height, rect.width / aspect);
            rect = {rect.x + (rect.width - width)/2, rect.y + (rect.height - height)/2, width, height};
        }
        rlViewport(int(rect.x + 0.5f), int(rect.y + 0.5f), int(rect.width + 0.5f), int(rect.height + 0.5f));
    }

    void EndOverlay() {
        if (!s_camera) return;
        EndMode3D();
        if (s_target != nullptr) EndTextureMode();
        else rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    }

    void EndView() {
        s_camera = nullptr;
        s_target = nullptr;
    }

}; // namespace Lil