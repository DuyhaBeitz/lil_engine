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
        if (!TextureExists(handle)) return nullptr;
        return &(textures.at(handle));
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
        if (auto* old = GetTextureData(handle)) {
            if (old->id == texture_data.id) return;
            TextureRemove(handle);
        }
        textures[handle] = texture_data;
        if (texture_settings.find(handle) == texture_settings.end()) texture_settings[handle] = GenTextureSettings(textures.at(handle));
    }

    void TextureAdd(Texture handle, std::string filename) {
        Texture2D texture_data = LoadTexture(PrepareAsset(handle.Key(), filename).c_str());
        if (!texture_data.id) return;
        TextureAdd(handle, texture_data);
    }

    void TextureAdd(std::string filename) {
        Texture handle = AssetKey(filename);
        TextureAdd(handle, filename);
    }

    void TextureRemove(Texture handle) {
        if (TextureExists(handle)) {
            // A backend can share the same texture between several material slots.
            Texture2D old = textures.at(handle);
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
            if (TextureExists(handle)) settings = GenTextureSettings(textures.at(handle));
        }
    }
    void ApplyTextureSettings(Texture handle) {
        TextureSettingsApply(texture_settings.at(handle), textures.at(handle));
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

        Texture2D& tex = textures.at(handle);
        RenderTexture2D rt = LoadRenderTexture(tex.width, tex.height);

        BeginTextureMode(rt);
            ClearBackground(BLANK);
            DrawTexture(tex, 0, 0, WHITE);
        EndTextureMode();

        Image img = LoadImageFromTexture(rt.texture);   // RGBA8 on every platform
        ImageFlipVertical(&img);                        // render textures are stored upside down

        UnloadRenderTexture(rt);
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

