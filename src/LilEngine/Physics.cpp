#include "Physics.hpp"
#include "Assets/Model.hpp"
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <cmath>
#include <thread>

void PhysicsSystem::Init() {
	JPH::RegisterDefaultAllocator();

	JPH::Trace = TraceImpl;
	JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;)

	JPH::Factory::sInstance = new JPH::Factory();

	JPH::RegisterTypes();

    m_temp_allocator = std::make_unique<JPH::TempAllocatorImpl>(10 * 1024 * 1024);

	m_job_system = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, std::thread::hardware_concurrency() - 1);

	const JPH::uint cMaxBodies = 1024 * 10;
	const JPH::uint cNumBodyMutexes = 0;
	const JPH::uint cMaxBodyPairs = 1024;
	const JPH::uint cMaxContactConstraints = 1024;
	m_broad_phase_layer_interface = std::make_unique<BPLayerInterfaceImpl>();
    m_object_vs_broadphase_layer_filter = std::make_unique<ObjectVsBroadPhaseLayerFilterImpl>();
    m_object_vs_object_layer_filter = std::make_unique<ObjectLayerPairFilterImpl>();
    m_physics_system = std::make_unique<JPH::PhysicsSystem>();
	m_physics_system->Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints, *m_broad_phase_layer_interface.get(), *m_object_vs_broadphase_layer_filter.get(), *m_object_vs_object_layer_filter.get());

	m_body_activation_listener = std::make_unique<MyBodyActivationListener>();
	m_physics_system->SetBodyActivationListener(m_body_activation_listener.get());
	

	m_contact_listener = std::make_unique<MyContactListener>();
	m_physics_system->SetContactListener(m_contact_listener.get());

	JPH::BodyInterface &body_interface = m_physics_system->GetBodyInterface();

    m_debug_renderer = std::make_unique<RaylibJoltDebugRenderer>();
}

JPH::RefConst<JPH::Shape> PhysicsSystem::GenerateModelCollider(const Lil::Assets::Model& model, Vector3 scale) {
    const auto revision = Lil::Assets::ModelRevision(model);
    if (!revision) {
        m_model_hulls.erase(model.Key());
        return nullptr;
    }

    auto valid = [](float x) { return std::isfinite(x) && std::abs(x) > 1.0e-6f; };
    if (!valid(scale.x) || !valid(scale.y) || !valid(scale.z)) return nullptr;

    auto& cached = m_model_hulls[model.Key()];
    if (cached.revision != revision) {
        cached = {revision, nullptr};
        auto vertices = Lil::Assets::ModelVertices(model);
        JPH::ConvexHullShapeSettings settings;
        settings.mPoints.reserve(vertices.size());
        for (const auto& v : vertices) {
            if (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z))
                settings.mPoints.emplace_back(v.x, v.y, v.z);
        }
        if (settings.mPoints.size() >= 4) {
            auto hull = settings.Create();
            if (hull.IsValid() && hull.Get()->GetVolume() > 0)
                cached.shape = hull.Get();
        }
        if (!cached.shape)
            TraceLog(LOG_WARNING, "Cannot build a solid convex hull for %s", model.Key().c_str());
    }

    if (!cached.shape) return nullptr;
    auto scaled = cached.shape->ScaleShape(JPH::Vec3(scale.x, scale.y, scale.z));
    if (!scaled.IsValid()) return nullptr;
    return scaled.Get();
}

void PhysicsSystem::Step(float delta_time) {
    const int cCollisionSteps = 1;
    m_physics_system->Update(delta_time, cCollisionSteps, m_temp_allocator.get(), m_job_system.get());
}

void PhysicsSystem::DrawDebug() {
    JPH::BodyManager::DrawSettings draw_settings;
    draw_settings.mDrawShape = true;
    draw_settings.mDrawShapeWireframe = true;
    m_physics_system->DrawBodies(draw_settings, m_debug_renderer.get());
}

JPH::PhysicsSystem* PhysicsSystem::GetSystem() { return m_physics_system.get(); }
JPH::BodyInterface& PhysicsSystem::GetBodyInterface() { return m_physics_system->GetBodyInterface(); }
JPH::TempAllocator* PhysicsSystem::GetTempAllocator() { return m_temp_allocator.get(); }
JPH::DebugRenderer* PhysicsSystem::GetDebugRender() { return m_debug_renderer.get(); }