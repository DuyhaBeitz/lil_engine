#pragma once

#include "Component.hpp"
#include "Assets/Texture.hpp"

class DecalComponent : public Component {
public:
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()

    Lil::Assets::Texture m_texture_key;

    void Draw() override;
    void SetTexture(Lil::Assets::Texture texture) { m_texture_key = texture; }
    Lil::Assets::Texture TextureKey() const { return m_texture_key; }
};

LIL_REFLECT(DecalComponent, bases<Component>,
    field(m_texture_key)
)
LIL_SER_BEGIN(DecalComponent)
LIL_SER_BASE(Component)
LIL_SER_FIELD(m_texture_key)
LIL_SER_END()
