#include "Components/ParticleEmitterComponent.hpp"
#include "Components/TextureParticleEmitterComponent.hpp"
#include "Render/Texture3D.hpp"
#include <utils/MathHelper.hpp>
#include <raymath.h>
#include <algorithm>
#include <cmath>

Vector3 ParticleEmitterBase::EmitterPosition() const {
    return GetPosition();
}

void ParticleEmitterBase::SimulationUpdate(Actor& actor, float delta_time) {
    Component::SimulationUpdate(actor, delta_time);
    Tick(delta_time);
}

void ParticleEmitterComponent::Draw() {
    Component::Draw();
    if (m_infos.empty()) return;
    m_buffer.Draw(m_model_key);
}

void ParticleEmitterComponent::SetModel(Lil::Assets::Model model_key) { m_model_key = model_key; }
Lil::Assets::Model ParticleEmitterComponent::ModelKey() const { return m_model_key; }

void ParticleEmitterBase::DebugDraw() {
    Component::DebugDraw();
    const Vector3 origin = EmitterPosition();
    DrawSphereWires(origin, 0.1f, 6, 6, YELLOW);
    DrawCubeWiresV(origin, Vector3Scale(m_spawn_extent, 2.0f), YELLOW);
}

void ParticleEmitterBase::Play() {
    if (m_paused && m_active && !m_finished) {
        m_paused = false;
        return;
    }
    m_active = true;
    Restart();
}

void ParticleEmitterBase::Pause() { m_paused = true; }

void ParticleEmitterBase::Stop() {
    m_active = false;
    m_was_active = false;
    m_paused = false;
}

void ParticleEmitterBase::Reset() {
    m_particles.clear();
    m_infos.clear();
    Restart();
    m_was_active = m_active;
}

void ParticleEmitterBase::Burst(int count) {
    for (int i = 0; i < count && int(m_particles.size()) < m_max_particles; ++i) Spawn(0.0f);
    UploadInstances();
}

bool ParticleEmitterBase::IsPlaying() const { return m_active && !m_finished && !m_paused; }
bool ParticleEmitterBase::IsAlive() const   { return IsPlaying() || !m_particles.empty(); }
int  ParticleEmitterBase::ParticleCount() const { return int(m_particles.size()); }

void ParticleEmitterBase::Restart() {
    m_elapsed = 0.0f;
    m_spawn_accumulator = 0.0f;
    m_finished = false;
    m_paused = false;
    m_burst_pending = true;
    m_was_active = true;
}

void ParticleEmitterBase::Tick(float dt) {
    // catches m_active being flipped by the inspector or by code
    if (m_active && !m_was_active) Restart();
    m_was_active = m_active;

    if (m_paused) return;
    dt = std::clamp(dt, 0.0f, 0.1f);    // a long hitch must not explode the sim

    // age and move the living, swap-removing the dead
    for (size_t i = 0; i < m_particles.size();) {
        Particle& p = m_particles[i];
        Integrate(p, dt);
        if (p.age >= p.lifetime) {
            p = m_particles.back();
            m_particles.pop_back();
        } else {
            ++i;
        }
    }

    // honour a lowered limit
    const size_t limit = size_t(std::max(m_max_particles, 0));
    if (m_particles.size() > limit) m_particles.resize(limit);

    if (m_active && !m_finished) Emit(dt);
    UploadInstances();
}

void ParticleEmitterBase::Emit(float dt) {
    if (m_burst_pending) {
        m_burst_pending = false;
        for (int i = 0; i < m_burst_count && int(m_particles.size()) < m_max_particles; ++i) Spawn(0.0f);
    }

    const bool timed = m_duration > 0.0f;
    const float emit_time = timed ? std::clamp(m_duration - m_elapsed, 0.0f, dt) : dt;

    m_spawn_accumulator += std::max(m_spawn_rate, 0.0f) * emit_time;
    const int count = int(m_spawn_accumulator);
    m_spawn_accumulator -= float(count);

    // spread spawn times across the frame so fast emitters don't clump
    for (int i = 0; i < count && int(m_particles.size()) < m_max_particles; ++i) {
        Spawn(emit_time * (float(count - i) - 0.5f) / float(count));
    }

    if (!timed) return;
    m_elapsed += dt;
    if (m_elapsed < m_duration) return;

    if (m_looping) {
        m_elapsed = std::fmod(m_elapsed, m_duration);
        m_burst_pending = true;
    } else {
        m_finished = true;      // m_active is left alone so it serializes as authored
    }
}

float ParticleEmitterBase::Random(float min, float max) {
    const float t = std::uniform_real_distribution<float>(0.0f, 1.0f)(m_rng);
    return min + (max - min) * t;
}

Vector3 ParticleEmitterBase::RandomDirection() {
    // uniform on a sphere
    const float y = Random(-1.0f, 1.0f);
    const float angle = Random(0.0f, 2.0f * PI);
    const float ring = std::sqrt(std::max(0.0f, 1.0f - y * y));
    return {ring * std::cos(angle), y, ring * std::sin(angle)};
}

void ParticleEmitterBase::Spawn(float age) {
    Particle p{};

    p.position = {
        Random(-m_spawn_extent.x, m_spawn_extent.x),
        Random(-m_spawn_extent.y, m_spawn_extent.y),
        Random(-m_spawn_extent.z, m_spawn_extent.z),
    };
    if (!m_local_space) p.position = Vector3Add(p.position, EmitterPosition());

    p.velocity = {
        m_initial_velocity.x + Random(-m_velocity_random.x, m_velocity_random.x),
        m_initial_velocity.y + Random(-m_velocity_random.y, m_velocity_random.y),
        m_initial_velocity.z + Random(-m_velocity_random.z, m_velocity_random.z),
    };

    p.velocity = Vector3Add(p.velocity,
        Vector3Scale(RandomDirection(), Random(m_radial_speed_min, m_radial_speed_max)));

    p.lifetime = std::max(Random(m_lifetime_min, m_lifetime_max), 0.001f);
    p.size_scale = 1.0f + Random(-m_size_random, m_size_random);
    p.axis = RandomDirection();
    p.angle = Random(-m_rotation_random, m_rotation_random) * DEG2RAD;
    p.spin = Random(m_spin_min, m_spin_max) * DEG2RAD;

    Integrate(p, age);
    if (p.age < p.lifetime) m_particles.push_back(p);
}

void ParticleEmitterBase::Integrate(Particle& p, float dt) const {
    p.velocity = Vector3Add(p.velocity, Vector3Scale(m_gravity, dt));
    p.velocity = Vector3Scale(p.velocity, std::exp(-std::max(m_drag, 0.0f) * dt));
    p.position = Vector3Add(p.position, Vector3Scale(p.velocity, dt));
    p.angle += p.spin * dt;
    p.age += dt;
}

void ParticleEmitterBase::BuildInstances(bool billboard) {
    const Vector3 offset = m_local_space ? EmitterPosition() : Vector3{0.0f, 0.0f, 0.0f};

    m_infos.resize(m_particles.size());
    for (size_t i = 0; i < m_particles.size(); ++i) {
        const Particle& p = m_particles[i];
        const float t = std::clamp(p.age / p.lifetime, 0.0f, 1.0f);
        const float size = std::max(Lerp(m_size_start, m_size_end, t) * p.size_scale, 0.0f);

        InstanceInfo& info = m_infos[i];
        info.position = Vector3Add(p.position, offset);
        info.rotation = QuaternionFromAxisAngle(billboard ? Vector3{0, 0, 1} : p.axis, p.angle);
        info.scale = {size, size, size};
        info.color = ColorLerp(m_color_start, m_color_end, t);
    }
}

void ParticleEmitterComponent::UploadInstances() {
    BuildInstances(false);
    if (!m_infos.empty()) m_buffer.Upload(m_infos);
}

void TextureParticleEmitterComponent::Draw() {
    Component::Draw();
    Lil::Render::DrawBillboard3DInstanced(m_texture_key, m_infos);
}
