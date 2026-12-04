#pragma once
#include <array>
#include <cstddef>
#include <span>
#include <vector>
#include "Gate.h"

// n-qubit register stored as a density matrix rho (dim x dim, row-major).
// A density matrix instead of a state vector so noise and decoherence are
// exact channels rather than Monte Carlo guesses. Qubit 0 is the most
// significant bit of a basis index, so |q0 q1 q2> reads left to right.
class QuantumRegister
{
public:
    explicit QuantumRegister(int numQubits);

    int qubits() const { return n; }
    size_t dim() const { return d; }

    void reset();
    void apply(const Mat2& u, int target);
    void applyControlled(const Mat2& u, int control, int target);
    void swap(int a, int b);
    void phaseFlip(size_t basis);
    void channel(std::span<const Mat2> kraus, int target);
    // closed forms of the noise channels, one pass over rho each instead of
    // a copy per Kraus operator (decoherence runs every frame)
    void amplitudeDamp(int target, double gamma);
    void dephase(int target, double keep);
    void depolarize(int target, double p);

    // Measures one qubit in the Z basis and collapses the register.
    // r is a uniform sample in [0, 1).
    int measure(int qubit, double r);
    double probabilityOfOne(int qubit) const;
    // Projects onto qubit == bit and renormalizes. Returns that outcome's
    // probability beforehand; at ~0 the register is left untouched.
    double project(int qubit, int bit);

    cd at(size_t row, size_t col) const { return rho[row * d + col]; }
    double probability(size_t basis) const { return rho[basis * d + basis].real(); }
    double trace() const;
    double purity() const;
    std::array<double, 3> bloch(int qubit) const;

private:
    size_t bit(int qubit) const { return size_t(1) << (n - 1 - qubit); }
    void left(const Mat2& u, size_t tmask, size_t cmask);
    void right(const Mat2& u, size_t tmask, size_t cmask);

    int n;
    size_t d;
    std::vector<cd> rho;
};
