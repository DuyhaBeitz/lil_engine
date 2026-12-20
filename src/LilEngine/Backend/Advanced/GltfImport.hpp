#pragma once
#include <r3d/r3d.h>
#include <string>
#include <vector>

namespace Lil::Backend {
    R3D_Model LoadGltf(const std::string& path, R3D_ImportFlags flags,
                       std::vector<int>& indices, int& materialCount);
}
