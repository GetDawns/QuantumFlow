#include "Simulator.h"
#include <cmath>
#include <limits>

namespace
{
void diffuse(QuantumRegister& r)
{
    // H^n (2|0><0| - I) H^n, written as H^n, flip |0>, H^n (global phase -1 is unobservable)
    for (int q = 0; q < r.qubits(); ++q)
        r.apply(gates::H(), q);
    r.phaseFlip(0);
    for (int q = 0; q < r.qubits(); ++q)
        r.apply(gates::H(), q);
}
}

Simulator::Simulator(int qubits) : noisy(qubits), ideal(qubits) {}

void Simulator::resize(int qubits)
{
    noisy = QuantumRegister(qubits);
    ideal = QuantumRegister(qubits);
    idealValid = true;
    ops.clear();
}

void Simulator::reset()
{
    noisy.reset();
    ideal.reset();
    idealValid = true;
    ops.clear();
}

void Simulator::afterGate(int qubit)
{
    if (noise.gateError > 0)
        noisy.depolarize(qubit, noise.gateError);
}

void Simulator::gate(const std::string& label, const Mat2& u, int target)
{
    noisy.apply(u, target);
    ideal.apply(u, target);
    afterGate(target);
    ops.push_back({ .kind = Op::Kind::Gate, .label = label, .target = target });
}

void Simulator::controlled(const std::string& label, const Mat2& u, int control, int target)
{
    noisy.applyControlled(u, control, target);
    ideal.applyControlled(u, control, target);
    afterGate(control);
    afterGate(target);
    ops.push_back({ .kind = Op::Kind::Controlled, .label = label, .target = target, .control = control });
}

void Simulator::swap(int a, int b)
{
    if (a == b)
        return;
    noisy.swap(a, b);
    ideal.swap(a, b);
    afterGate(a);
    afterGate(b);
    ops.push_back({ .kind = Op::Kind::Swap, .label = "SWAP", .target = a, .control = b });
}

void Simulator::oracle(size_t basis)
{
    noisy.phaseFlip(basis);
    ideal.phaseFlip(basis);
    for (int q = 0; q < qubits(); ++q)
        afterGate(q);
    ops.push_back({ .kind = Op::Kind::Oracle, .label = "Oracle", .basis = basis });
}

void Simulator::diffusion()
{
    diffuse(noisy);
    diffuse(ideal);
    for (int q = 0; q < qubits(); ++q)
        afterGate(q);
    ops.push_back({ .kind = Op::Kind::Diffusion, .label = "Diffuse" });
}

int Simulator::measure(int qubit)
{
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    const int outcome = noisy.measure(qubit, uniform(rng));
    if (idealValid && ideal.project(qubit, outcome) == 0)
        idealValid = false;
    ops.push_back({ .kind = Op::Kind::Measure, .label = "M", .target = qubit, .outcome = outcome });
    return outcome;
}

// Continuous T1 relaxation and dephasing over a time step. Both channels
// compose exactly, so splitting time into frames doesn't change the result.
void Simulator::evolve(double seconds)
{
    if (seconds <= 0)
        return;
    if (noise.relaxRate > 0)
    {
        const double gamma = 1 - std::exp(-noise.relaxRate * seconds);
        for (int q = 0; q < qubits(); ++q)
            noisy.amplitudeDamp(q, gamma);
    }
    if (noise.dephaseRate > 0)
    {
        const double keep = std::exp(-noise.dephaseRate * seconds);
        for (int q = 0; q < qubits(); ++q)
            noisy.dephase(q, keep);
    }
}

// Tr(rho_ideal rho), exact because the ideal run stays pure
double Simulator::fidelity() const
{
    if (!idealValid)
        return std::numeric_limits<double>::quiet_NaN();
    double f = 0;
    for (size_t i = 0; i < noisy.dim(); ++i)
        for (size_t j = 0; j < noisy.dim(); ++j)
            f += (ideal.at(i, j) * std::conj(noisy.at(i, j))).real();
    return f;
}

// Shannon entropy of the measurement distribution, in bits
double Simulator::entropyBits() const
{
    double h = 0;
    for (size_t i = 0; i < noisy.dim(); ++i)
    {
        const double p = noisy.probability(i);
        if (p > 1e-15)
            h -= p * std::log2(p);
    }
    return h;
}

// l1-norm of coherence, scaled to [0, 1] by its maximum (dim - 1)
double Simulator::coherence() const
{
    double c = 0;
    for (size_t i = 0; i < noisy.dim(); ++i)
        for (size_t j = 0; j < noisy.dim(); ++j)
            if (i != j)
                c += std::abs(noisy.at(i, j));
    return c / double(noisy.dim() - 1);
}
