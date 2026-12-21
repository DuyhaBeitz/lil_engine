#pragma once

#include "JoltWrapper.hpp"
#include "PhysicsDebugRenderer.hpp"
#include <unordered_map>

namespace Lil::Assets { class Model; }

class PhysicsSystem {
private:
    std::unique_ptr<JPH::TempAllocatorImpl> m_temp_allocator;
    std::unique_ptr<JPH::JobSystemThreadPool> m_job_system;
    std::unique_ptr<JPH::PhysicsSystem> m_physics_system;

    // Jolt required interfaces (implement basic versions of these)
    std::unique_ptr<BPLayerInterfaceImpl> m_broad_phase_layer_interface;
    std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilter> m_object_vs_broadphase_layer_filter;
    std::unique_ptr<JPH::ObjectLayerPairFilter> m_object_vs_object_layer_filter;

    std::unique_ptr<MyBodyActivationListener> m_body_activation_listener;
    std::unique_ptr<MyContactListener> m_contact_listener;
    std::unique_ptr<RaylibJoltDebugRenderer> m_debug_renderer;

    struct CachedHull {
        uint64_t revision = 0;
        JPH::RefConst<JPH::Shape> shape;
    };
    std::unordered_map<std::string, CachedHull> m_model_hulls;


public:
    PhysicsSystem() = default;;
    ~PhysicsSystem() = default;;

    void Init();
    void Step(float delta_time);
    void DrawDebug();

    // A shared solid convex hull in model coordinates. Returns null for unavailable
    // or degenerate geometry. A non-unit scale wraps the same underlying hull.
    JPH::RefConst<JPH::Shape> GenerateModelCollider(const Lil::Assets::Model& model, Vector3 scale = {1, 1, 1});

    JPH::PhysicsSystem* GetSystem();
    JPH::BodyInterface& GetBodyInterface();
    JPH::TempAllocator* GetTempAllocator();
    JPH::DebugRenderer* GetDebugRender();
};