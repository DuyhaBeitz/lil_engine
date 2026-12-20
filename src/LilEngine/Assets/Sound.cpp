#include "Assets/Sound.hpp"
#include "LilEngine.hpp"

void SetSoundPosition(const Camera& listener, Sound sound, const Vector3& position, float maxDist, float volume_multiplier) {
    Vector3 direction = Vector3Subtract(position, listener.position);
    float distance = Vector3Length(direction);
    
    float dist = 1.0f + (distance / maxDist);
    float attenuation = 1.0f / (dist * dist);
    attenuation = Clamp(attenuation, 0.0f, 1.0f);
    
    Vector3 normalizedDirection = Vector3Normalize(direction);
    Vector3 forward = Vector3Normalize(Vector3Subtract(listener.target, listener.position));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, listener.up));
    
    float dotProduct = Vector3DotProduct(forward, normalizedDirection);
    if (dotProduct < 0.0f) attenuation *= (1.0f + dotProduct * 0.5f);
    
    float pan = 0.5f - 0.5f * Vector3DotProduct(normalizedDirection, right);

    SetSoundVolume(sound, attenuation*volume_multiplier);
    SetSoundPan(sound, pan);
};

namespace Lil::Assets {

    void SoundData::Load(std::string filename) {
        if (!IsAudioDeviceReady()) {
            TraceLog(LOG_WARNING, "Audio unavailable for %s", filename.c_str());
            return;
        }
        auto sound = LoadSound(filename.c_str());
        if (!IsSoundValid(sound)) {
            TraceLog(LOG_WARNING, "Cannot load sound %s", filename.c_str());
            return;
        }
        Unload();
        aliases[0] = sound;
        for (int i = 1; i < ALIASES_PER_SOUND; i++){
            aliases[i] = LoadSoundAlias(aliases[0]);
        }
    }

    void SoundData::Unload() {
        for (int i = 1; i < ALIASES_PER_SOUND; i++) {
            if (IsSoundValid(aliases[i])) UnloadSoundAlias(aliases[i]);
            aliases[i] = {};
        }
        if (IsSoundValid(aliases[0])) UnloadSound(aliases[0]);
        aliases[0] = {};
    }

    void SoundData::Play(float volume, float pitch) {
        for (int i = 0; i < ALIASES_PER_SOUND; i++){
            if (IsSoundValid(aliases[i]) && !IsSoundPlaying(aliases[i])) {
                SetSoundVolume(aliases[i], volume * volume_multiplier * Lil::Audio().GetSFXVolume());
                SetSoundPitch(aliases[i], pitch);
                PlaySound(aliases[i]);
                break;
            }
        }
    }

    void SoundData::Stop() {
        for (const auto& alias : aliases) {
            if (IsSoundValid(alias)) StopSound(alias);
        }
    }

    void SoundData::Play3D(const Camera &listener, const Vector3 &position, float maxDist, float volume, float pitch) {
        for (int i = 0; i < ALIASES_PER_SOUND; i++){
            if (IsSoundValid(aliases[i]) && !IsSoundPlaying(aliases[i])) {
                SetSoundPosition(listener, aliases[i], position, maxDist, volume * volume_multiplier * Lil::Audio().GetSFXVolume());
                SetSoundPitch(aliases[i], pitch);
                PlaySound(aliases[i]);
                break;
            }
        }
    }

    void SoundData::PlayContinuous3D(int alias_index, const Camera &listener, const Vector3 &position, float maxDist, float volume, float pitch) {
        if (alias_index < 0 || alias_index >= ALIASES_PER_SOUND || !IsSoundValid(aliases[alias_index])) return;
        SetSoundPosition(listener, aliases[alias_index], position, maxDist, volume * volume_multiplier * Lil::Audio().GetSFXVolume());
        SetSoundPitch(aliases[alias_index], pitch);
        if (!IsSoundPlaying(aliases[alias_index])) {    
            PlaySound(aliases[alias_index]);
        }
    }

    void SoundData::StopContinuous(int alias_index) {
        if (alias_index < 0 || alias_index >= ALIASES_PER_SOUND || !IsSoundValid(aliases[alias_index])) return;
        StopSound(aliases[alias_index]);
    }

    // manager
    static std::unordered_map<Sound, SoundData> sounds;
    static std::unordered_map<Sound, SoundSettings> sound_settings;

    std::unordered_map<Sound, SoundSettings> &SoundSettingsMap() {
        return sound_settings;
    }

    static SoundSettings GenSoundSettings(const SoundData& sound_data);
    static void SoundSettingsApply(const SoundSettings& settings, SoundData& sound_data);

    bool SoundExists(Sound handle) {
        return sounds.find(handle) != sounds.end();
    }
    bool SoundSettingsExists(Sound handle) {
        return sound_settings.find(handle) != sound_settings.end();
    }

    SoundData *GetSoundData(Sound handle)
    {
        auto it = sounds.find(handle);
        return it == sounds.end() ? nullptr : &it->second;
    }

    void SoundAdd(Sound handle, SoundData& sound_data) {
        if (!handle.IsSet() || !IsSoundValid(sound_data.aliases[0])) return;
        if (auto* old = GetSoundData(handle)) {
            if (old->aliases[0].stream.buffer == sound_data.aliases[0].stream.buffer) return;
            old->Unload();
        }
        sounds[handle] = sound_data;
        if (!SoundSettingsExists(handle)) sound_settings[handle] = GenSoundSettings(sound_data);
    }

    void SoundAdd(Sound handle, std::string filename) {
        filename = ResolveAssetFile(handle.Key(), filename);
        if (filename.empty()) return;
        SoundData sound_data;
        sound_data.Load(filename);
        if (!IsSoundValid(sound_data.aliases[0])) return;
        SoundAdd(handle, sound_data);
    }

    void SoundAdd(std::string filename) {
        Sound handle = AssetKey(filename);
        SoundAdd(handle, filename);
    }

    void SoundRemove(Sound handle) {
        if (auto* sound = GetSoundData(handle)) {
            sound->Unload();
            sounds.erase(handle);
        }
    }

    SoundSettings GenSoundSettings(const SoundData& sound_data) {
        SoundSettings settings;
        settings.volume_multiplier = sound_data.volume_multiplier;
        return settings;
    }
    void SoundSettingsApply(const SoundSettings& settings, SoundData& sound_data) {
        sound_data.volume_multiplier = settings.volume_multiplier;
    }

    void UpdateAllSoundSettings() {
        for (auto& [handle, settings] : sound_settings) {
            if (auto* data = GetSoundData(handle)) settings = GenSoundSettings(*data);
        }
    }
    void ApplyAllSoundSettings() {
        for (auto& [handle, settings] : sound_settings) {
            if (auto* sound = GetSoundData(handle)) SoundSettingsApply(settings, *sound);
        }
    }

    void ApplySoundSettings(Sound handle) {
        auto* sound = GetSoundData(handle);
        auto it = sound_settings.find(handle);
        if (sound && it != sound_settings.end()) SoundSettingsApply(it->second, *sound);
    }

    void UnloadAllSounds() {
        for (auto& [handle, sound] : sounds) {
            sound.Unload();
        }
        sounds.clear();
    }

} // namespace Lil::Assets
