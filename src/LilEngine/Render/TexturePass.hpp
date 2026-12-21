#pragma once
#include <raylib.h>

namespace Lil::Render {
    void BeginTexturePass(const Camera3D& camera);
    void EndTexturePass();
    void UnloadTexturePass();
}
