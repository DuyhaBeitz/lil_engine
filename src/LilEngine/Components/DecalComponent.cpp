#include "Components/DecalComponent.hpp"
#include "Render/Texture3D.hpp"

void DecalComponent::Draw() {
    Component::Draw();
    Lil::Render::DrawDecal(m_texture_key, GetTransform());
}
