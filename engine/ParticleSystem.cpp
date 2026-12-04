#include "ParticleSystem.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace
{
std::mt19937 rng(42);
std::uniform_real_distribution<float> unit(0.0f, 1.0f);

constexpr float kEmitPerSecond = 1800.0f; // at probability 1
constexpr size_t kMaxParticles = 6000;
}

ImVec2 ParticleSystem::slot(size_t index, size_t count, ImVec2 center, float radius)
{
    if (count == 1)
        return center;
    const float a = -std::numbers::pi_v<float> / 2 + 2 * std::numbers::pi_v<float> * float(index) / float(count);
    return ImVec2(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
}

// cluster size shrinks as the ring gets crowded
float ParticleSystem::spread(size_t count, float radius, float scale)
{
    const float gap = 2 * std::numbers::pi_v<float> * radius / float(std::max<size_t>(count, 2));
    return std::clamp(gap * 0.32f, 3.0f * scale, 20.0f * scale);
}

void ParticleSystem::update(float dt, std::span<const double> probs, std::span<const ImVec4> colors, ImVec2 center, float radius, float scale)
{
    dt = std::min(dt, 0.1f); // a stalled frame (window drag) shouldn't dump a burst

    for (Particle& p : particles)
    {
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.vel.x *= 1.0f - 0.8f * dt;
        p.vel.y *= 1.0f - 0.8f * dt;
        p.life -= dt;
    }
    std::erase_if(particles, [](const Particle& p) { return p.life <= 0; });

    if (pending.size() != probs.size())
        pending.assign(probs.size(), 0.0f);

    const float r = spread(probs.size(), radius, scale);
    for (size_t i = 0; i < probs.size(); ++i)
    {
        pending[i] += float(probs[i]) * kEmitPerSecond * dt;
        const ImVec2 c = slot(i, probs.size(), center, radius);
        for (; pending[i] >= 1.0f; pending[i] -= 1.0f)
        {
            if (particles.size() >= kMaxParticles)
            {
                pending[i] = 0;
                break;
            }
            // denser in the middle: radius from the mean of two uniforms
            const float a = 2 * std::numbers::pi_v<float> * unit(rng);
            const float d = r * (unit(rng) + unit(rng)) * 0.5f;
            const float speed = (4.0f + 14.0f * unit(rng)) * scale;
            Particle p;
            p.pos = ImVec2(c.x + d * std::cos(a), c.y + d * std::sin(a));
            p.vel = ImVec2(speed * std::cos(a), speed * std::sin(a));
            p.color = colors[i];
            p.maxLife = 1.2f + unit(rng);
            p.life = p.maxLife;
            particles.push_back(p);
        }
    }
}

void ParticleSystem::draw(ImDrawList* drawList, float scale) const
{
    for (const Particle& p : particles)
    {
        const float age = p.maxLife - p.life;
        const float alpha = std::min(1.0f, age / 0.15f) * (p.life / p.maxLife);
        ImVec4 c = p.color;
        c.w = alpha * 0.16f;
        drawList->AddCircleFilled(p.pos, 3.4f * scale, ImGui::ColorConvertFloat4ToU32(c), 10);
        c.w = alpha * 0.9f;
        drawList->AddCircleFilled(p.pos, 1.3f * scale, ImGui::ColorConvertFloat4ToU32(c), 6);
    }
}
