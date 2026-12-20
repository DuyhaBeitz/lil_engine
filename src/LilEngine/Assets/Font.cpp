#include "Assets/Font.hpp"
#include <raylib.h>

namespace Lil::Assets {
    // manager
    static std::unordered_map<Font, ::Font> fonts;
    static std::unordered_map<Font, Image> images;
    static std::unordered_map<Font, std::string> font_filepaths;
    static std::unordered_map<Font, FontSettings> font_settings;

    std::unordered_map<Font, FontSettings>& FontSettingsMap() {
        return font_settings;
    }

    static FontSettings GenFontSettings(const ::Font& font_data);

    static ::Font LoadFontBySettings(std::string filename, FontSettings settings) {
        std::vector<int> codepoints;
        auto addRange = [&](int first, int last) {
            for (int cp = first; cp <= last; ++cp) {
                codepoints.push_back(cp);
            }
        };

        if (settings.language_codepoints) {
            // English + Spanish + German + French + Portuguese
            // Basic Latin
            addRange(0x0020, 0x007E);

            // Latin-1 Supplement
            addRange(0x00A0, 0x00FF);

            // Latin Extended-A / B
            addRange(0x0100, 0x024F);

            // Latin Extended Additional
            addRange(0x1E00, 0x1EFF);

            // Russian: Cyrillic
            addRange(0x0400, 0x04FF);

            // Japanese: Hiragana
            addRange(0x3040, 0x309F);

            // Japanese: Katakana
            addRange(0x30A0, 0x30FF);

            // Japanese: Katakana Phonetic Extensions
            addRange(0x31F0, 0x31FF);

            // Japanese / Chinese: CJK Unified Ideographs
            addRange(0x4E00, 0x9FFF);

            // Simplified Chinese / Japanese compatibility forms
            addRange(0xF900, 0xFAFF);

            // Korean: Hangul Jamo
            addRange(0x1100, 0x11FF);

            // Korean: Hangul Compatibility Jamo
            addRange(0x3130, 0x318F);

            // Korean: Hangul Syllables
            addRange(0xAC00, 0xD7AF);

            // CJK punctuation
            addRange(0x3000, 0x303F);

            // Full-width forms
            addRange(0xFF00, 0xFFEF);
        }

        if (settings.numbers_codepoints) {
            // ASCII digits
            addRange(0x0030, 0x0039);

            // Superscript and subscript numbers
            addRange(0x00B2, 0x00B3);
            addRange(0x00B9, 0x00B9);
            addRange(0x2070, 0x2079);
            addRange(0x2080, 0x2089);

            // Full-width digits
            addRange(0xFF10, 0xFF19);
        }

        if (settings.special_codepoints) {
            // ASCII punctuation and symbols
            addRange(0x0021, 0x002F);
            addRange(0x003A, 0x0040);
            addRange(0x005B, 0x0060);
            addRange(0x007B, 0x007E);

            // General punctuation
            addRange(0x2000, 0x206F);

            // Currency symbols
            addRange(0x20A0, 0x20CF);

            // Mathematical operators
            addRange(0x2200, 0x22FF);

            // Arrows
            addRange(0x2190, 0x21FF);

            // Geometric shapes
            addRange(0x25A0, 0x25FF);

            // CJK symbols and punctuation
            addRange(0x3000, 0x303F);

            // Full-width punctuation
            addRange(0xFF01, 0xFF0F);
            addRange(0xFF1A, 0xFF20);
            addRange(0xFF3B, 0xFF40);
            addRange(0xFF5B, 0xFF65);
        }

        if (settings.awesome_fa_icons) {
            // Font Awesome Private Use Area
            addRange(0xF000, 0xF8FF);
        }

        // Sort and deduplicate.
        std::sort(codepoints.begin(), codepoints.end());

        codepoints.erase(
            std::unique(codepoints.begin(), codepoints.end()),
            codepoints.end()
        );

        if (codepoints.empty()) {
            return LoadFont(filename.c_str());
        }

        return LoadFontEx(
            filename.c_str(),
            settings.fontSize,
            codepoints.data(),
            static_cast<int>(codepoints.size())
        );
    }


    bool FontExists(Font handle) {
        return fonts.find(handle) != fonts.end();
    }
    bool FontSettingsExists(Font handle) {
        return font_settings.find(handle) != font_settings.end();
    }

    ::Font *GetFontData(Font handle) {
        if (!FontExists(handle)) return nullptr;
        return &(fonts.at(handle));
    }

    void FontAdd(Font handle, ::Font& font_data) {
        if (FontExists(handle)) UnloadFont(fonts.at(handle));
        fonts[handle] = font_data;
        if (font_settings.find(handle) == font_settings.end()) font_settings[handle] = GenFontSettings(fonts.at(handle));
    }

    void FontAdd(Font handle, std::string filename, FontSettings settings) {
        filename = PrepareAsset(handle.Key(), filename);
        font_settings[handle] = settings;
        ::Font font = LoadFontBySettings(filename, settings);
        font_filepaths[handle] = filename;
        FontAdd(handle, font);
    }

    void FontAdd(std::string filename, FontSettings settings) {
        Font handle = AssetKey(filename);
        FontAdd(handle, filename, settings);
    }

    void FontRemove(Font handle) {
        if (FontExists(handle)) {
            ::UnloadFont(*GetFontData(handle));
            fonts.erase(handle);
        }
    }

    FontSettings GenFontSettings(const ::Font& font_data) {
        FontSettings settings;
        settings.fontSize = font_data.baseSize;
        return settings;
    }

    void UpdateAllFontSettings() {
        for (auto& [handle, settings] : font_settings) {
            settings = GenFontSettings(fonts.at(handle));
        }
    }
    void ApplyFontSettings(Font handle) {
        if (!font_filepaths.contains(handle)) return;
        if (FontExists(handle)) UnloadFont(fonts[handle]);
        fonts[handle] = LoadFontBySettings(font_filepaths[handle], font_settings[handle]);
    }
    void ApplyAllFontSettings() {
        for (auto& [handle, settings] : font_settings) {
            auto it = fonts.find(handle);
            if (it == fonts.end()) continue;
            ApplyFontSettings(handle);
        }
    }

    void UnloadAllFonts() {
        for (auto& [handle, font] : fonts) {
            UnloadFont(font);
        }
        fonts.clear();
        font_filepaths.clear();
    }

} // namespace Lil::Assets

