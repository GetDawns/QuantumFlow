#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include "algorithms/Algorithms.h"

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++failures;
}

static bool near(double a, double b, double eps = 1e-9) { return std::abs(a - b) < eps; }

int main()
{
    using std::numbers::pi;

    {
        QuantumRegister r(1);
        r.apply(gates::H(), 0);
        auto b = r.bloch(0);
        check(near(r.probability(0), 0.5) && near(r.probability(1), 0.5), "H|0> is an even split");
        check(near(b[0], 1) && near(b[1], 0) && near(b[2], 0), "H|0> sits on +x of the Bloch sphere");
        r.apply(gates::S(), 0);
        b = r.bloch(0);
        check(near(b[0], 0) && near(b[1], 1), "S rotates +x to +y");
    }
    {
        QuantumRegister r(1);
        r.apply(gates::Ry(pi), 0);
        check(near(r.probability(1), 1), "Ry(pi) flips |0> to |1>");
        r.apply(gates::T(), 0);
        r.apply(gates::T(), 0);
        r.apply(gates::Sdg(), 0);
        check(near(r.purity(), 1) && near(r.probability(1), 1), "T T S-dagger is identity up to phase");
    }
    {
        Simulator sim(2);
        algorithms::bellPair(sim, 0, 1);
        const auto& s = sim.state();
        check(near(s.probability(0), 0.5) && near(s.probability(3), 0.5), "Bell pair: |00> and |11> only");
        check(near(s.purity(), 1), "Bell pair is pure");
        auto b = s.bloch(0);
        check(near(std::hypot(b[0], b[1], b[2]), 0), "Bell pair: each qubit alone is maximally mixed");
        const int m0 = sim.measure(0);
        check(near(sim.state().probability(m0 ? 3 : 0), 1), "measuring one Bell qubit fixes the other");
    }
    {
        Simulator sim(2);
        sim.gate("X", gates::X(), 0);
        sim.swap(0, 1);
        check(near(sim.state().probability(1), 1), "X on q0 then SWAP gives |01>");
    }
    {
        Simulator sim(3);
        algorithms::grover(sim, 6);
        check(sim.state().probability(6) > 0.94, "Grover 3 qubits finds |110> with p > 0.94");
        Simulator big(5);
        algorithms::grover(big, 19);
        check(big.state().probability(19) > 0.99, "Grover 5 qubits finds |10011> with p > 0.99");
        check(algorithms::groverIterations(2) == 1, "Grover on 2 qubits needs exactly 1 iteration");
    }
    {
        Simulator sim(3);
        sim.gate("X", gates::X(), 2); // |001> = |x = 1>
        algorithms::qft(sim);
        bool flat = true, phases = true;
        for (size_t k = 0; k < 8; ++k)
        {
            flat = flat && near(sim.state().probability(k), 1.0 / 8);
            double expected = std::remainder(2 * pi * double(k) / 8, 2 * pi);
            double got = std::arg(sim.state().at(k, 0));
            phases = phases && near(std::remainder(got - expected, 2 * pi), 0, 1e-9);
        }
        check(flat, "QFT|1> has uniform probabilities");
        check(phases, "QFT|1> phases step by 2pi/8");
    }
    {
        Simulator sim(1);
        sim.gate("X", gates::X(), 0);
        sim.noise.relaxRate = 50;
        sim.evolve(1.0);
        check(sim.state().probability(0) > 0.999999, "strong T1 relaxation decays |1> to |0>");

        Simulator ph(1);
        ph.gate("H", gates::H(), 0);
        ph.noise.dephaseRate = 50;
        for (int i = 0; i < 100; ++i)
            ph.evolve(0.01); // frame-sized steps must match one big step
        check(near(ph.state().purity(), 0.5, 1e-9), "full dephasing leaves |+> maximally mixed");
        check(near(ph.state().probability(0), 0.5), "dephasing keeps populations");
        check(ph.coherence() < 1e-9, "dephasing removes coherence");
    }
    {
        Simulator sim(3);
        sim.noise.gateError = 0.05;
        algorithms::grover(sim, 5);
        check(near(sim.state().trace(), 1), "noisy Grover keeps trace 1");
        check(sim.state().purity() < 1 && sim.fidelity() < 1, "gate errors lower purity and fidelity");
        check(sim.state().probability(5) > 0.5, "noisy Grover still favours the target");
    }
    {
        Simulator sim(3);
        algorithms::groverPrepare(sim);
        check(near(sim.entropyBits(), 3), "uniform 3-qubit state has 3 bits of entropy");
        check(near(sim.coherence(), 1), "uniform superposition is maximally coherent");
        check(near(sim.fidelity(), 1), "noiseless run has fidelity 1");
    }
    {
        // closed-form decoherence must equal the Kraus-operator definition
        auto prepare = [](QuantumRegister& r)
        {
            r.apply(gates::H(), 0);
            r.applyControlled(gates::X(), 0, 1);
            r.apply(gates::Ry(0.7), 2);
            r.applyControlled(gates::Phase(1.1), 2, 0);
            r.apply(gates::T(), 1);
        };
        const double g = 0.37, keep = 0.61;
        QuantumRegister a(3), b(3);
        prepare(a);
        prepare(b);
        const Mat2 ad[] = { { 1, 0, 0, std::sqrt(1 - g) }, { 0, std::sqrt(g), 0, 0 } };
        const double lambda = 1 - keep * keep;
        const Mat2 dp[] = { { 1, 0, 0, std::sqrt(1 - lambda) }, { 0, 0, 0, std::sqrt(lambda) } };
        const double p = 0.23, sa = std::sqrt(1 - p), sb = std::sqrt(p / 3);
        const Mat2 dep[] = { { sa, 0, 0, sa }, { 0, sb, sb, 0 }, { 0, cd(0, -sb), cd(0, sb), 0 }, { sb, 0, 0, -sb } };
        a.channel(ad, 1);
        a.channel(dp, 2);
        a.channel(dep, 0);
        b.amplitudeDamp(1, g);
        b.dephase(2, keep);
        b.depolarize(0, p);
        double diff = 0;
        for (size_t i = 0; i < 8; ++i)
            for (size_t j = 0; j < 8; ++j)
                diff = std::max(diff, std::abs(a.at(i, j) - b.at(i, j)));
        check(diff < 1e-12, "closed-form T1, T2 and depolarizing match their Kraus channels");
    }
    {
        Simulator sim(8);
        algorithms::groverPrepare(sim);
        sim.noise.relaxRate = 0.5;
        sim.noise.dephaseRate = 0.5;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 60; ++i)
            sim.evolve(1.0 / 60);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 60;
        std::printf("      (8-qubit decoherence step: %.2f ms)\n", ms);
        check(ms < 8.0, "8-qubit decoherence fits in a frame");
        check(near(sim.state().trace(), 1), "decoherence keeps trace 1");
    }
    {
        check(gates::angleLabel(pi / 4) == "\xCF\x80/4", "angle label pi/4");
        check(gates::angleLabel(-3 * pi / 2) == "-3\xCF\x80/2", "angle label -3pi/2");
    }

    std::printf("\n%s (%d failed)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
