#include "Algorithms.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace algorithms
{
void bellPair(Simulator& sim, int a, int b)
{
    sim.gate("H", gates::H(), a);
    sim.controlled("X", gates::X(), a, b);
}

void ghz(Simulator& sim)
{
    sim.gate("H", gates::H(), 0);
    for (int q = 1; q < sim.qubits(); ++q)
        sim.controlled("X", gates::X(), q - 1, q);
}

// QFT|x> = 1/sqrt(N) sum_k exp(2 pi i x k / N) |k>, with q0 as the most significant bit
void qft(Simulator& sim)
{
    const int n = sim.qubits();
    for (int j = 0; j < n; ++j)
    {
        sim.gate("H", gates::H(), j);
        for (int k = j + 1; k < n; ++k)
        {
            const double theta = std::numbers::pi / double(1 << (k - j));
            sim.controlled("P(" + gates::angleLabel(theta) + ")", gates::Phase(theta), k, j);
        }
    }
    for (int i = 0; i < n / 2; ++i)
        sim.swap(i, n - 1 - i);
}

// Optimal count: each iteration rotates by 2*theta where sin(theta) = 1/sqrt(N)
int groverIterations(int qubits)
{
    const double theta = std::asin(1.0 / std::sqrt(double(1 << qubits)));
    return std::max(1, int(std::lround(std::numbers::pi / (4 * theta) - 0.5)));
}

void groverPrepare(Simulator& sim)
{
    for (int q = 0; q < sim.qubits(); ++q)
        sim.gate("H", gates::H(), q);
}

void groverIterate(Simulator& sim, size_t target)
{
    sim.oracle(target);
    sim.diffusion();
}

void grover(Simulator& sim, size_t target)
{
    sim.reset();
    groverPrepare(sim);
    for (int i = 0; i < groverIterations(sim.qubits()); ++i)
        groverIterate(sim, target);
}
}
