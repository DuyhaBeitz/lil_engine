#include "Assets/Texture.hpp"
#include <raylib.h>

namespace Lil::Assets {
    // manager
    static std::unordered_map<Texture, Texture2D> textures;
    static std::unordered_map<Texture, Image> images;
    static std::unordered_map<Texture, TextureSettings> texture_settings;

    std::unordered_map<Texture, TextureSettings>& TextureSettingsMap() {
        return texture_settings;
    }

    static TextureSettings GenTextureSettings(const Texture2D& texture_data);
    static void TextureSettingsApply(const TextureSettings& settings, Texture2D& texture_data);

    bool TextureExists(Texture handle) {
        return textures.find(handle) != textures.end();
    }
    bool TextureSettingsExists(Texture handle) {
        return texture_settings.find(handle) != texture_settings.end();
    }

    Texture2D *GetTextureData(Texture handle) {
        auto it = textures.find(handle);
        return it == textures.end() ? nullptr : &it->second;
    }

    Texture HandleFromTextureData(Texture2D texture_data) {
        std::string res = "None";
        for (auto& [handle, t] : textures) {
            if (t.id != 0 && t.id == texture_data.id) {
                res = handle.Key();
                break;
            }
        }
        return Texture(res);
    }

    void TextureAdd(Texture handle, Texture2D& texture_data) {
        if (!handle.IsSet() || !IsTextureValid(texture_data)) return;
        if (auto* old = GetTextureData(handle)) {
            if (old->id == texture_data.id) return;
            TextureRemove(handle);
        }
        textures[handle] = texture_data;
        if (!TextureSettingsExists(handle)) texture_settings[handle] = GenTextureSettings(texture_data);
    }

    void TextureAdd(Texture handle, std::string filename) {
        filename = ResolveAssetFile(handle.Key(), filename);
        if (filename.empty()) return;
        Texture2D texture_data = LoadTexture(filename.c_str());
        if (!IsTextureValid(texture_data)) {
            TraceLog(LOG_WARNING, "Cannot load texture %s", filename.c_str());
            return;
        }
        TextureAdd(handle, texture_data);
    }

    void TextureAdd(std::string filename) {
        Texture handle = AssetKey(filename);
        TextureAdd(handle, filename);
    }

    void TextureRemove(Texture handle) {
        if (auto* texture = GetTextureData(handle)) {
            // A backend can share the same texture between several material slots.
            Texture2D old = *texture;
            textures.erase(handle);
            if (!HandleFromTextureData(old).IsSet()) UnloadTexture(old);
            if (auto it = images.find(handle); it != images.end()) {
                UnloadImage(it->second);
                images.erase(it);
            }
        }
    }

    TextureSettings GenTextureSettings(const Texture2D& texture_data) {
        TextureSettings settings;
        settings.pixel_format = texture_data.format;
        settings.filter       = TEXTURE_FILTER_POINT;
        settings.wrap         = TEXTURE_WRAP_CLAMP;
        return settings;
    }
    void TextureSettingsApply(const TextureSettings& settings, Texture2D& texture_data) {
        texture_data.format = settings.pixel_format;
        SetTextureFilter(texture_data, settings.filter);
        SetTextureWrap(texture_data, settings.wrap);
    }

    void UpdateAllTextureSettings() {
        for (auto& [handle, settings] : texture_settings) {
            if (auto* data = GetTextureData(handle)) settings = GenTextureSettings(*data);
        }
    }
    void ApplyTextureSettings(Texture handle) {
        auto* texture = GetTextureData(handle);
        auto it = texture_settings.find(handle);
        if (texture && it != texture_settings.end()) TextureSettingsApply(it->second, *texture);
    }
    void ApplyAllTextureSettings() {
        for (auto& [handle, settings] : texture_settings) {
            auto it = textures.find(handle);
            if (it == textures.end()) continue;
            TextureSettingsApply(settings, it->second);
        }
    }

    Image GetTextureImage(Texture handle) {
        auto it = images.find(handle);
        if (it != images.end()) return it->second;

        auto* tex = GetTextureData(handle);
        if (!tex) return {};
        RenderTexture2D rt = LoadRenderTexture(tex->width, tex->height);
        if (!IsRenderTextureValid(rt)) return {};

        BeginTextureMode(rt);
            ClearBackground(BLANK);
            DrawTexture(*tex, 0, 0, WHITE);
        EndTextureMode();

        Image img = LoadImageFromTexture(rt.texture);   // RGBA8 on every platform
        UnloadRenderTexture(rt);
        if (!IsImageValid(img)) return {};
        ImageFlipVertical(&img); // render textures are stored upside down
        images[handle] = img;
        return img;
    }

    void UnloadAllTextures() {
        std::set<unsigned int> unloaded;
        for (auto& [handle, texture] : textures) {
            if (unloaded.insert(texture.id).second) UnloadTexture(texture);
        }
        textures.clear();
        for (auto& [_, image] : images) UnloadImage(image);
        images.clear();
    }

} // namespace Lil::Assets

