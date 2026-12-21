#pragma once
#include "ParticleEmitterBase.hpp"

class TextureParticleEmitterComponent : public ParticleEmitterBase {
public:
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()

    Lil::Assets::Texture m_texture_key;

    void Draw() override;
    void SetTexture(Lil::Assets::Texture texture) { m_texture_key = texture; }
    Lil::Assets::Texture TextureKey() const { return m_texture_key; }

private:
    void UploadInstances() override { BuildInstances(true); }
};
LIL_REFLECT(TextureParticleEmitterComponent, bases<ParticleEmitterBase>,
    field(m_texture_key)
)
LIL_SER_BEGIN(TextureParticleEmitterComponent)
LIL_SER_BASE(Component)
SerializeEmitter(ar);
LIL_SER_FIELD(m_texture_key)
LIL_SER_END()
