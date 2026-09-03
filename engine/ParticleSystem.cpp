#include "ParticleSystem.h"
#include <algorithm>
#include <cmath>
#include <random>

static std::mt19937 rng(42);
static std::uniform_real_distribution<float> randF(-1.0f, 1.0f);
static std::uniform_real_distribution<float> randPos(0.0f, 1.0f);

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void ParticleSystem::init()
{
    particles.clear();
    particles.reserve(maxParticles);
}

void ParticleSystem::reset()
{
    particles.clear();
}

void ParticleSystem::spawnParticle(int stateIndex, int numStates, float probability, float phase, float canvasWidth, float canvasHeight)
{
    if (particles.size() >= (size_t)maxParticles) return;

    // arrange states in a circle in the canvas center
    float angle = (2.0f * (float)M_PI * stateIndex) / numStates;
    float radius = 180.0f;
    float cx = canvasWidth * 0.5f + radius * std::cos(angle);
    float cy = canvasHeight * 0.5f + radius * std::sin(angle);

    Particle p;
    p.x = cx + randF(rng) * 20.0f;
    p.y = cy + randF(rng) * 20.0f;
    p.vx = randF(rng) * 15.0f * probability;
    p.vy = randF(rng) * 15.0f * probability;
    p.maxLifetime = 1.5f + randPos(rng) * 1.0f;
    p.lifetime = p.maxLifetime;

    // phase -> color (HSV to RGB)
    float hue = (phase + (float)M_PI) / (2.0f * (float)M_PI); // 0 to 1
    float h = hue * 6.0f;
    int hi = (int)h % 6;
    float f = h - (int)h;
    float q = 1.0f - f;
    float t = f;

    switch (hi)
    {
    case 0: p.r = 1.0f; p.g = t;    p.b = 0.0f; break;
    case 1: p.r = q;    p.g = 1.0f; p.b = 0.0f; break;
    case 2: p.r = 0.0f; p.g = 1.0f; p.b = t;    break;
    case 3: p.r = 0.0f; p.g = q;    p.b = 1.0f; break;
    case 4: p.r = t;    p.g = 0.0f; p.b = 1.0f; break;
    case 5: p.r = 1.0f; p.g = 0.0f; p.b = q;    break;
    default: p.r = 1.0f; p.g = 1.0f; p.b = 1.0f; break;
    }

    particles.push_back(p);
}

void ParticleSystem::update(float dt, QuantumRegister* qreg, int numQubits, float canvasWidth, float canvasHeight)
{
    int numStates = 1 << numQubits;

    // update existing particles
    for (auto& p : particles)
    {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.lifetime -= dt;
    }

    // remove dead particles
    particles.erase(
        std::remove_if(particles.begin(), particles.end(),
            [](const Particle& p) { return p.lifetime <= 0.0f; }),
        particles.end()
    );

    // spawn new particles based on quantum state
    for (int i = 0; i < numStates; i++)
    {
        float prob = (float)std::norm(qreg->amplitudes[i]);
        float phase = std::arg(qreg->amplitudes[i]);

        // more probability = more particles spawned per frame
        int spawnCount = (int)(prob * 20.0f);
        for (int j = 0; j < spawnCount; j++)
            spawnParticle(i, numStates, prob, phase, canvasWidth, canvasHeight);
    }
}