#pragma once
#include "ParticleEmitterBase.hpp"
#include "Render/InstanceBuffer.hpp"

class ParticleEmitterComponent : public ParticleEmitterBase {
public:
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()

    Lil::Assets::Model m_model_key;

    void Draw() override;
    void SetModel(Lil::Assets::Model model_key);
    Lil::Assets::Model ModelKey() const;

private:
    Lil::Render::InstanceBuffer m_buffer;
    void UploadInstances() override;
};
LIL_REFLECT(ParticleEmitterComponent, bases<ParticleEmitterBase>,
    field(m_model_key)
)
LIL_SER_BEGIN(ParticleEmitterComponent)
LIL_SER_BASE(Component)
SerializeEmitter(ar);
LIL_SER_FIELD(m_model_key)
LIL_SER_END()
