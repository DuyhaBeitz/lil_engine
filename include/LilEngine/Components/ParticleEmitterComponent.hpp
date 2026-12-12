#pragma once
#include <random>
#include <vector>
#include "Component.hpp"
#include "Assets.hpp"
#include "Serialization.hpp"
#include "Reflection.hpp"
#include "Render/InstanceBuffer.hpp"

class ParticleEmitterComponent : public Component {
public:
    // ---- Emitter ----
    bool  m_active = true;          // on/off switch; switching it on restarts the system
    bool  m_looping = true;
    float m_duration = 2.0f;        // seconds per loop, <= 0 means endless
    float m_spawn_rate = 100.0f;    // particles per second
    int   m_burst_count = 0;        // spawned at the start of every loop
    int   m_max_particles = 1000;
    bool  m_local_space = false;    // true: living particles follow the component

    // ---- Spawn ----
    Vector3 m_spawn_extent = {0.0f, 0.0f, 0.0f};     // random box half extent
    float   m_lifetime_min = 1.0f;
    float   m_lifetime_max = 2.0f;

    // ---- Motion ----
    Vector3 m_initial_velocity = {0.0f, 4.0f, 0.0f};
    Vector3 m_velocity_random  = {1.0f, 1.0f, 1.0f}; // +/- per axis
    float   m_radial_speed_min = 0.0f;               // random direction on a sphere
    float   m_radial_speed_max = 0.0f;
    Vector3 m_gravity = {0.0f, -9.81f, 0.0f};
    float   m_drag = 0.0f;

    // ---- Over lifetime ----
    float m_size_start = 0.25f;
    float m_size_end = 0.0f;
    float m_size_random = 0.0f;                      // 0..1, fraction of size
    Color m_color_start = {255, 255, 255, 255};
    Color m_color_end   = {255, 255, 255, 0};
    float m_rotation_random = 0.0f;                  // initial tilt, +/- degrees
    float m_spin_min = 0.0f;                         // degrees per second
    float m_spin_max = 0.0f;

    // ---- Rendering ----
    Lil::Assets::Model m_model_key;                  // loaded or generated

public:
    LIL_REFLECTABLE()
    LIL_SERIALIZABLE()

    ParticleEmitterComponent() = default;
    virtual ~ParticleEmitterComponent() = default;

    virtual void DebugDraw() override;
    virtual void Draw() override;
    virtual void SimulationUpdate(Actor& actor, float delta_time) override;

    void SetModel(Lil::Assets::Model model_key);
    Lil::Assets::Model ModelKey() const;

    void Tick(float dt);        // advances the simulation and uploads instances

    void Play();                // resumes if paused, otherwise restarts
    void Pause();               // freezes emission and particles
    void Stop();                // stops emitting, living particles finish
    void Reset();               // kills all particles and rewinds
    void Burst(int count);      // spawns immediately, even while stopped

    bool IsPlaying() const;     // emitting right now
    bool IsAlive() const;       // emitting or has living particles
    int  ParticleCount() const;

private:
    struct Particle {
        Vector3 position;
        Vector3 velocity;
        float age;
        float lifetime;
        float size_scale;
        Vector3 axis;           // tumble axis
        float angle;            // radians
        float spin;             // radians per second
    };

    std::vector<Particle> m_particles;
    std::vector<InstanceInfo> m_infos;
    Lil::Render::InstanceBuffer m_buffer;
    std::minstd_rand m_rng{std::random_device{}()};

    float m_elapsed = 0.0f;
    float m_spawn_accumulator = 0.0f;
    bool  m_was_active = false;
    bool  m_finished = false;
    bool  m_paused = false;
    bool  m_burst_pending = false;

    Vector3 EmitterPosition() const;
    float Random(float min, float max);
    Vector3 RandomDirection();
    void Restart();
    void Spawn(float age);
    void Integrate(Particle& particle, float dt) const;
    void Emit(float dt);
    void UploadInstances();
};
LIL_REFLECT(ParticleEmitterComponent, bases<Component>,
    field(m_active),
    field(m_looping),
    field(m_duration),
    field(m_spawn_rate),
    field(m_burst_count),
    field(m_max_particles),
    field(m_local_space),
    field(m_spawn_extent),
    field(m_lifetime_min),
    field(m_lifetime_max),
    field(m_initial_velocity),
    field(m_velocity_random),
    field(m_radial_speed_min),
    field(m_radial_speed_max),
    field(m_gravity),
    field(m_drag),
    field(m_size_start),
    field(m_size_end),
    field(m_size_random),
    field(m_color_start),
    field(m_color_end),
    field(m_rotation_random),
    field(m_spin_min),
    field(m_spin_max),
    field(m_model_key)
)
LIL_SER_BEGIN(ParticleEmitterComponent)
LIL_SER_BASE(Component)
LIL_SER_FIELD(m_active)
LIL_SER_FIELD(m_looping)
LIL_SER_FIELD(m_duration)
LIL_SER_FIELD(m_spawn_rate)
LIL_SER_FIELD(m_burst_count)
LIL_SER_FIELD(m_max_particles)
LIL_SER_FIELD(m_local_space)
LIL_SER_FIELD(m_spawn_extent)
LIL_SER_FIELD(m_lifetime_min)
LIL_SER_FIELD(m_lifetime_max)
LIL_SER_FIELD(m_initial_velocity)
LIL_SER_FIELD(m_velocity_random)
LIL_SER_FIELD(m_radial_speed_min)
LIL_SER_FIELD(m_radial_speed_max)
LIL_SER_FIELD(m_gravity)
LIL_SER_FIELD(m_drag)
LIL_SER_FIELD(m_size_start)
LIL_SER_FIELD(m_size_end)
LIL_SER_FIELD(m_size_random)
LIL_SER_FIELD(m_color_start)
LIL_SER_FIELD(m_color_end)
LIL_SER_FIELD(m_rotation_random)
LIL_SER_FIELD(m_spin_min)
LIL_SER_FIELD(m_spin_max)
LIL_SER_FIELD(m_model_key)
LIL_SER_END()