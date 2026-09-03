#pragma once
#include <vector>
#include "quantum/QuantumRegister.h"

struct Particle
{
    float x, y;
    float vx, vy;
    float r, g, b;
    float lifetime;
    float maxLifetime;
};

class ParticleSystem
{
public:
    std::vector<Particle> particles;
    int maxParticles = 5000;

    void init();
    void update(float dt, QuantumRegister* qreg, int numQubits, float canvasWidth, float canvasHeight);
    void reset();

private:
    void spawnParticle(int stateIndex, int numStates, float probability, float phase, float canvasWidth, float canvasHeight);
};