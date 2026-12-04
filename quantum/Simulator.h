#pragma once
#include <cstdint>
#include <random>
#include <string>
#include <vector>
#include "QuantumRegister.h"

// One step of the circuit, kept so the UI can draw what was applied.
struct Op
{
    enum class Kind { Gate, Controlled, Swap, Oracle, Diffusion, Measure };
    Kind kind;
    std::string label;
    int target = -1;
    int control = -1; // Controlled: control qubit, Swap: second qubit
    size_t basis = 0; // Oracle: marked basis state
    int outcome = -1; // Measure: observed bit
};

struct Noise
{
    double gateError = 0;   // depolarizing probability after every gate, per touched qubit
    double relaxRate = 0;   // amplitude damping (T1) rate, 1/s
    double dephaseRate = 0; // pure dephasing rate, 1/s
};

// Runs a circuit twice: on the noisy register everything is shown from, and on
// a noiseless twin that only exists so fidelity has something to compare to.
class Simulator
{
public:
    explicit Simulator(int qubits = 3);

    Noise noise;

    int qubits() const { return noisy.qubits(); }
    const QuantumRegister& state() const { return noisy; }
    const std::vector<Op>& circuit() const { return ops; }

    void resize(int qubits);
    void reset();
    void seed(uint64_t s) { rng.seed(s); }

    void gate(const std::string& label, const Mat2& u, int target);
    void controlled(const std::string& label, const Mat2& u, int control, int target);
    void swap(int a, int b);
    void oracle(size_t basis);
    void diffusion();
    int measure(int qubit);
    void evolve(double seconds);

    double fidelity() const; // NaN once noise produced an outcome the ideal run calls impossible
    double entropyBits() const;
    double coherence() const;

private:
    void afterGate(int qubit);

    QuantumRegister noisy;
    QuantumRegister ideal;
    bool idealValid = true;
    std::vector<Op> ops;
    std::mt19937_64 rng{ std::random_device{}() };
};
