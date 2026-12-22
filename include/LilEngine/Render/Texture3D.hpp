#pragma once

#include "Assets/Texture.hpp"
#include "Render/InstanceInfo.hpp"
#include <span>

namespace Lil::Render {
    // Local X/Z span the image. Y is the projection depth.
    void DrawDecal(const Assets::Texture& texture, const Transform& transform);

    // Call between BeginScene and EndScene. The quad is centered in the local
    // XY plane. Scale X/Y specify its full width/height in world units.
    void DrawTexture3D(const Assets::Texture& texture, const Transform& transform, Color tint = WHITE);
    void DrawTexture3DInstanced(const Assets::Texture& texture, std::span<const InstanceInfo> instances);

    // Billboards follow the view's right/up axes, keeping only local Z spin.
    void DrawBillboard3D(const Assets::Texture& texture, const Transform& transform, Color tint = WHITE);
    void DrawBillboard3DInstanced(const Assets::Texture& texture, std::span<const InstanceInfo> instances);
}
