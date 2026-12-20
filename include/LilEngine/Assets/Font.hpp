#pragma once

#include <raylib.h>
#include "AssetRef.hpp"
#include "Paths.hpp"
#include "Serialization.hpp"
#include "Reflection.hpp"
#include "ReflAttributes.hpp"
#include "utils/NameHelper.hpp"

struct FontSettings : Reflectable {
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()

    int fontSize = 64;
    bool language_codepoints = true; // most common langages
    bool numbers_codepoints = true;
    bool special_codepoints = true; // braces, exclamations ect.
    bool awesome_fa_icons = false;
};
LIL_REFLECT(FontSettings, bases<>,
    field(fontSize),
    field(language_codepoints),
    field(numbers_codepoints),
    field(special_codepoints),
    field(awesome_fa_icons)
)
LIL_SER_BEGIN(FontSettings)
LIL_SER_FIELD(fontSize)
LIL_SER_FIELD(language_codepoints)
LIL_SER_FIELD(numbers_codepoints)
LIL_SER_FIELD(special_codepoints)
LIL_SER_FIELD(awesome_fa_icons)
LIL_SER_END()

namespace Lil::Assets {

    // manager
    class Font : public AssetRef, public Reflectable {
    public:
        LIL_REFLECTABLE()
        using AssetRef::AssetRef;
    };
}// namespace Lil::Assets

LIL_REFLECT_EX(Lil::Assets::Font, bases<>, Lil_Assets_Font)
LIL_ASSET_REF_HASH(Lil::Assets::Font)

namespace Lil::Assets {
    std::unordered_map<Font, FontSettings>& FontSettingsMap();

    const FontSettings default_font_settings{};

    ::Font* GetFontData(Font handle);
    bool FontExists(Font handle);
    bool FontSettingsExists(Font handle);
    void FontAdd(Font handle, ::Font& font_data);
    void FontAdd(Font handle, std::string filename, FontSettings settings);
    void FontAdd(std::string filename, FontSettings settings);
    void FontRemove(Font handle);

    void UpdateAllFontSettings();
    void ApplyFontSettings(Font handle);
    void ApplyAllFontSettings();

    template <class Archive>
    void save_fonts( Archive & ar ) {
        auto& font_settings = FontSettingsMap();
        LIL_SER_FIELD(font_settings);
    }
        
    template <class Archive>
    void load_fonts( Archive & ar ) {
        auto& font_settings = FontSettingsMap();
        LIL_SER_FIELD(font_settings);
        for (auto& [handle, settings] : FontSettingsMap()) {
            if (!handle.IsSet() || IsAssetGenerated(handle.Key())) continue;
            FontAdd(handle, AssetPath(handle.Key()), settings);
        }
    }

    void UnloadAllFonts();

} // namespace Lil::Assets