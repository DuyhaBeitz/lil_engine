#include "Components/ColliderComponent.hpp"

#include "utils/MathHelper.hpp"
#include "Physics.hpp"
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>

#include "LilEngine.hpp"
#include <utils/ColliderHelper.hpp>
#include <utils/MathHelper.hpp>

JPH::EMotionType GetJoltMotionType(BodyType type) {
    switch (type) {
        case BodyType::STATIC:    return JPH::EMotionType::Static;
        case BodyType::KINEMATIC: return JPH::EMotionType::Kinematic;
        case BodyType::DYNAMIC:   return JPH::EMotionType::Dynamic;
        default:                  return JPH::EMotionType::Dynamic;
    }
}


JPH::RefConst<JPH::Shape> CollisionShape::CreateJoltShape() const {
    switch (m_type) {
        case CollisionShapeType::SPHERE:
            return new JPH::SphereShape(m_radius);
            
        case CollisionShapeType::BOX:
            return new JPH::BoxShape(JphVector3NonNullScale(m_half_extends));
            
        case CollisionShapeType::MODEL:
            return Lil::Physics().GenerateModelCollider(m_model_key, m_model_scale);

        case CollisionShapeType::HEIGHTMAP:
            if (Lil::Assets::TextureExists(m_heightmap_texture_key)) {
                Image image = Lil::Assets::GetTextureImage(m_heightmap_texture_key);
                if (!IsImageValid(image)) break;
                auto res = GetHeightmapShapeSettings(image, m_map_size).Create().Get();
                return res;
            }
            break;
        default:
            break;
    }
    return new JPH::SphereShape(0.5f);
}

ColliderComponent::ColliderComponent(BodyType body_type) : Component(), m_type(body_type) {
    auto& body_interface = Lil::Physics().GetBodyInterface();
    
    JPH::StaticCompoundShapeSettings compound_settings;

    compound_settings.AddShape(
        JPH::Vec3::sZero(), 
        JPH::Quat::sIdentity(), 
        new JPH::BoxShapeSettings(JPH::Vec3(0.5f, 0.5f, 0.5f))
    );

    JPH::RefConst<JPH::Shape> default_shape = compound_settings.Create().Get();

    JPH::EMotionType motion_type = GetJoltMotionType(body_type);
    JPH::ObjectLayer layer = (motion_type == JPH::EMotionType::Static) ? JPH::Layers::NON_MOVING : JPH::Layers::MOVING;

    JPH::BodyCreationSettings settings(
        default_shape,
        JphVector3(GetTransform().translation),
        JphQuat(GetTransform().rotation),
        motion_type,
        layer
    );
    settings.mAllowDynamicOrKinematic = true;

    const JPH::Body* body = body_interface.CreateBody(settings);
    if (!body) {
        LIL_LOG_ERROR("Failed to create Jolt Body (max bodies limit reached or invalid settings)!");
        return;
    }
    m_body_id = body->GetID();
    body_interface.AddBody(m_body_id, JPH::EActivation::Activate);
}

ColliderComponent::~ColliderComponent() {
    if (!m_body_id.IsInvalid()) {
        auto& body_interface = Lil::Physics().GetBodyInterface();
        body_interface.RemoveBody(m_body_id);
        body_interface.DestroyBody(m_body_id);
    }
}

JPH::BodyID ColliderComponent::GetBodyID() const { return m_body_id; }

void ColliderComponent::RebuildShapes()
{
    if (m_body_id.IsInvalid()) return;

    m_built_shape_count = m_shapes.size();
    // In Jolt, combine all component shapes into a compound shape
    JPH::StaticCompoundShapeSettings compound_settings;
    for (auto& shape : m_shapes) {
        shape.m_needs_rebuild = false;
        if (shape.m_type == CollisionShapeType::MODEL)
            shape.m_model_revision = Lil::Assets::ModelRevision(shape.m_model_key);
        auto child = shape.CreateJoltShape();
        if (!child) continue;
        compound_settings.AddShape(
            JphVector3(shape.m_local_position),
            JphQuat(shape.m_local_rotation),
            child
        );
    }
    if (m_shapes.empty()) {
        compound_settings.AddShape(
            JPH::Vec3(0, 0, 0),
            JPH::Quat(0, 0, 0, 1),
            new JPH::SphereShape(0.5f));
    }

    if (compound_settings.mSubShapes.empty()) {
        // All selected models are unavailable. Discard any previous collider.
        Lil::Physics().GetBodyInterface().SetShape(m_body_id, new JPH::EmptyShape(), true, JPH::EActivation::DontActivate);
        return;
    }

    auto shape_result = compound_settings.Create();
    if (shape_result.IsValid()) {
        bool dynamic = Lil::Physics().GetBodyInterface().GetMotionType(m_body_id) == JPH::EMotionType::Dynamic;
        Lil::Physics().GetBodyInterface().SetShape(m_body_id, shape_result.Get(), dynamic, dynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    }
}

CollisionShape *ColliderComponent::AddShape(CollisionShape shape) {
    m_shapes.emplace_back(shape);
    return &(m_shapes.back());
}

void ColliderComponent::LayoutUpdate() {
    Component::LayoutUpdate();

    if (m_body_id.IsInvalid()) return;

    auto& bi = Lil::Physics().GetBodyInterface();

    JPH::EMotionType motion_type = GetJoltMotionType(m_type);
    JPH::ObjectLayer layer = (motion_type == JPH::EMotionType::Static) ? JPH::Layers::NON_MOVING : JPH::Layers::MOVING;

    bi.SetObjectLayer(m_body_id, layer);
    bi.SetPositionAndRotation(m_body_id, JphVector3(GetTransform().translation), JphQuat(GetTransform().rotation), JPH::EActivation::Activate);
    bi.SetMotionType(m_body_id, GetJoltMotionType(m_type), JPH::EActivation::Activate);
    
    if (motion_type != JPH::EMotionType::Static) {
        bi.SetLinearVelocity(m_body_id, JphVector3(m_linear_velocity));
        bi.SetAngularVelocity(m_body_id, JphVector3(m_angular_velocity));
    }
    
    bool rebuild = m_built_shape_count != m_shapes.size();
    for (auto& shape : m_shapes) {
        rebuild |= shape.m_needs_rebuild;
        if (shape.m_type == CollisionShapeType::MODEL)
            rebuild |= shape.m_model_revision != Lil::Assets::ModelRevision(shape.m_model_key);
    }

    if (rebuild) RebuildShapes();
}

void ColliderComponent::SimulationUpdate(Actor& actor, float delta_time) {
    Component::SimulationUpdate(actor, delta_time);
    
    if (m_body_id.IsInvalid()) return;

    auto& bi = Lil::Physics().GetBodyInterface();  

    Transform t = GetTransform();
    t.translation = RlVector3(bi.GetPosition(m_body_id));
    t.rotation = RlQuat(bi.GetRotation(m_body_id));
    SetTransform(t);

    actor.SetTransform(ApplyInverseLocalTransform(GetTransform(), m_local_transform));

    m_linear_velocity = RlVector3(bi.GetLinearVelocity(m_body_id));
    m_angular_velocity = RlVector3(bi.GetAngularVelocity(m_body_id));
}

void ColliderComponent::DebugDraw() {
    Component::DebugDraw();

    DrawDebugPhysicsBody(GetBodyID());
}

CollisionShape *ColliderComponent::GetFirstShape(CollisionShapeType type) {
    for (auto& shape : m_shapes) {
        if (shape.m_type == type) return &shape;
    }
    return nullptr;
}
