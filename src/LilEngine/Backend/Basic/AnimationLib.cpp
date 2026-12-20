#include "Assets/AnimationLib.hpp"
#include <unordered_map>
#include <vector>
#include <lil3d/lil3d.h>
#include "utils/NameHelper.hpp"
#include "Assets/Paths.hpp"
#include "BackendAccess.hpp"

namespace Lil::Assets {
    static std::unordered_map<std::string, LIL3D_AnimationLib> s_libs;

    std::vector<AnimationLib> AnimationLibKeys() {
        std::vector<AnimationLib> v;
        v.reserve(s_libs.size());
        for (auto& [key, lib] : s_libs) {
            v.push_back(AnimationLib(key));
        }
        return v;
    }

    bool AnimationLibExists(const AnimationLib& h) { return s_libs.contains(h.Key()); }

    void AnimationLibAdd(const AnimationLib& h, const std::string& filename) {
        auto path = ResolveAssetFile(h.Key(), filename);
        if (path.empty()) return;
        LIL3D_AnimationLib lib = LIL3D_LoadAnimationLib(path.c_str());
        if (!lib.animations || lib.count <= 0) {
            TraceLog(LOG_WARNING, "No animations loaded from %s", path.c_str());
            LIL3D_UnloadAnimationLib(lib);
            return;
        }
        AnimationLibRemove(h);                               // replace, freeing the old one
        s_libs.emplace(h.Key(), lib);
        Backend::BumpAssetGeneration();
    }

    void AnimationLibAdd(const std::string& filename) {
        AnimationLibAdd(AnimationLib(AssetKey(filename)), filename);
    }

    void AnimationLibRemove(const AnimationLib& h) {
        auto it = s_libs.find(h.Key());
        if (it == s_libs.end()) return;
        LIL3D_UnloadAnimationLib(it->second);
        s_libs.erase(it);
        Backend::BumpAssetGeneration();
    }

    void UnloadAllAnimationLibs() {
        for (auto& [_, lib] : s_libs) LIL3D_UnloadAnimationLib(lib);
        s_libs.clear();
        Backend::BumpAssetGeneration();
    }

    template <class Archive>
    void save_animation_libs(Archive& ar) {
        std::vector<std::string> animation_lib_keys;
        for (auto& [key, _] : s_libs)
            if (!IsAssetGenerated(key)) animation_lib_keys.push_back(key);
        LIL_SER_FIELD(animation_lib_keys);
    }

    template <class Archive>
    void load_animation_libs(Archive& ar) {
        std::vector<std::string> animation_lib_keys;
        LIL_SER_FIELD(animation_lib_keys);
        for (auto& key : animation_lib_keys) {
            AnimationLib handle(key);
            if (handle.IsSet() && !IsAssetGenerated(key)) AnimationLibAdd(handle, AssetPath(key));
        }
    }

    template void save_animation_libs<ArchiveOut>(ArchiveOut&);
    template void load_animation_libs<ArchiveIn>(ArchiveIn&);
}

namespace Lil::Backend {
    LIL3D_AnimationLib* RaylibAnimationLib(const Assets::AnimationLib& h) {
        auto it = Assets::s_libs.find(h.Key());
        return it == Assets::s_libs.end() ? nullptr : &it->second;
    }
}