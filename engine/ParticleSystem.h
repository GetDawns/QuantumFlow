#pragma once
#include <span>
#include <vector>
#include "imgui.h"

struct Particle
{
    ImVec2 pos;
    ImVec2 vel;
    ImVec4 color;
    float life;
    float maxLife;
};

// Particle field over a ring of basis states. Each state emits at a rate
// proportional to its probability, in the colour the caller gives it.
class ParticleSystem
{
public:
    void update(float dt, std::span<const double> probs, std::span<const ImVec4> colors, ImVec2 center, float radius, float scale);
    void draw(ImDrawList* drawList, float scale) const;
    void clear() { particles.clear(); }
    size_t size() const { return particles.size(); }

    static ImVec2 slot(size_t index, size_t count, ImVec2 center, float radius);
    static float spread(size_t count, float radius, float scale);

private:
    std::vector<Particle> particles;
    std::vector<float> pending; // fractional particles carried over between frames
};
