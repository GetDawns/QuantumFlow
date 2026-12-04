#include "QuantumRegister.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

static int checkedQubits(int numQubits)
{
    if (numQubits < 1 || numQubits > 10)
        throw std::invalid_argument("qubit count must be between 1 and 10");
    return numQubits;
}

QuantumRegister::QuantumRegister(int numQubits)
    : n(checkedQubits(numQubits)), d(size_t(1) << n), rho(d * d)
{
    rho[0] = 1;
}

void QuantumRegister::reset()
{
    std::fill(rho.begin(), rho.end(), cd(0));
    rho[0] = 1;
}

// rho <- U rho, U acting on the target bit of rows whose control bits are set
void QuantumRegister::left(const Mat2& u, size_t tmask, size_t cmask)
{
    for (size_t i = 0; i < d; ++i)
    {
        if ((i & tmask) || (i & cmask) != cmask)
            continue;
        cd* r0 = &rho[i * d];
        cd* r1 = &rho[(i | tmask) * d];
        for (size_t j = 0; j < d; ++j)
        {
            cd a = r0[j], b = r1[j];
            r0[j] = u[0] * a + u[1] * b;
            r1[j] = u[2] * a + u[3] * b;
        }
    }
}

// rho <- rho U^dagger, the column-side half of U rho U^dagger
void QuantumRegister::right(const Mat2& u, size_t tmask, size_t cmask)
{
    const cd u00 = std::conj(u[0]), u01 = std::conj(u[1]);
    const cd u10 = std::conj(u[2]), u11 = std::conj(u[3]);
    for (size_t j = 0; j < d; ++j)
    {
        if ((j & tmask) || (j & cmask) != cmask)
            continue;
        const size_t j1 = j | tmask;
        for (size_t i = 0; i < d; ++i)
        {
            cd a = rho[i * d + j], b = rho[i * d + j1];
            rho[i * d + j] = a * u00 + b * u01;
            rho[i * d + j1] = a * u10 + b * u11;
        }
    }
}

void QuantumRegister::apply(const Mat2& u, int target)
{
    left(u, bit(target), 0);
    right(u, bit(target), 0);
}

void QuantumRegister::applyControlled(const Mat2& u, int control, int target)
{
    if (control == target)
        throw std::invalid_argument("control and target must be different qubits");
    left(u, bit(target), bit(control));
    right(u, bit(target), bit(control));
}

void QuantumRegister::swap(int a, int b)
{
    if (a == b)
        return;
    applyControlled(gates::X(), a, b);
    applyControlled(gates::X(), b, a);
    applyControlled(gates::X(), a, b);
}

// Diagonal unitary with -1 on one basis state (Grover's oracle).
// Negating that row and column leaves the diagonal entry unchanged, as it should.
void QuantumRegister::phaseFlip(size_t basis)
{
    for (size_t j = 0; j < d; ++j)
        rho[basis * d + j] = -rho[basis * d + j];
    for (size_t i = 0; i < d; ++i)
        rho[i * d + basis] = -rho[i * d + basis];
}

// rho <- sum_k K rho K^dagger on one qubit
void QuantumRegister::channel(std::span<const Mat2> kraus, int target)
{
    const std::vector<cd> original = rho;
    std::vector<cd> sum(rho.size());
    for (const Mat2& k : kraus)
    {
        rho = original;
        apply(k, target);
        for (size_t idx = 0; idx < sum.size(); ++idx)
            sum[idx] += rho[idx];
    }
    rho = std::move(sum);
}

// Kraus {diag(1, sqrt(1-g)), sqrt(g)|0><1|}: populations of |1> flow into |0>,
// coherences between 0 and 1 shrink by sqrt(1-g)
void QuantumRegister::amplitudeDamp(int target, double gamma)
{
    const size_t m = bit(target);
    const double a = std::sqrt(1 - gamma);
    for (size_t i = 0; i < d; ++i)
    {
        if (i & m)
            continue;
        for (size_t j = 0; j < d; ++j)
        {
            if (j & m)
                continue;
            cd& e00 = rho[i * d + j];
            cd& e01 = rho[i * d + (j | m)];
            cd& e10 = rho[(i | m) * d + j];
            cd& e11 = rho[(i | m) * d + (j | m)];
            e00 += gamma * e11;
            e01 *= a;
            e10 *= a;
            e11 *= 1 - gamma;
        }
    }
}

// pure dephasing: entries whose row and column differ on this qubit scale by keep
void QuantumRegister::dephase(int target, double keep)
{
    const size_t m = bit(target);
    for (size_t i = 0; i < d; ++i)
        for (size_t j = 0; j < d; ++j)
            if ((i ^ j) & m)
                rho[i * d + j] *= keep;
}

// (1-p) rho + p/3 (X rho X + Y rho Y + Z rho Z): populations of 0 and 1 mix by
// 2p/3, coherences between them shrink by 1 - 4p/3
void QuantumRegister::depolarize(int target, double p)
{
    const size_t m = bit(target);
    const double mix = 2 * p / 3, coh = 1 - 4 * p / 3;
    for (size_t i = 0; i < d; ++i)
    {
        if (i & m)
            continue;
        for (size_t j = 0; j < d; ++j)
        {
            if (j & m)
                continue;
            cd& e00 = rho[i * d + j];
            cd& e11 = rho[(i | m) * d + (j | m)];
            const cd a = e00, b = e11;
            e00 = (1 - mix) * a + mix * b;
            e11 = (1 - mix) * b + mix * a;
            rho[i * d + (j | m)] *= coh;
            rho[(i | m) * d + j] *= coh;
        }
    }
}

double QuantumRegister::probabilityOfOne(int qubit) const
{
    double p = 0;
    for (size_t i = 0; i < d; ++i)
        if (i & bit(qubit))
            p += probability(i);
    return p;
}

double QuantumRegister::project(int qubit, int value)
{
    const double p1 = probabilityOfOne(qubit);
    const double p = value ? p1 : 1.0 - p1;
    if (p < 1e-12)
        return 0;
    const size_t m = bit(qubit);
    for (size_t i = 0; i < d; ++i)
        for (size_t j = 0; j < d; ++j)
        {
            cd& e = rho[i * d + j];
            const bool keep = (((i & m) != 0) == (value != 0)) && (((j & m) != 0) == (value != 0));
            e = keep ? e / p : cd(0);
        }
    return p;
}

int QuantumRegister::measure(int qubit, double r)
{
    const int outcome = r < probabilityOfOne(qubit) ? 1 : 0;
    project(qubit, outcome);
    return outcome;
}

double QuantumRegister::trace() const
{
    double t = 0;
    for (size_t i = 0; i < d; ++i)
        t += probability(i);
    return t;
}

double QuantumRegister::purity() const
{
    double p = 0;
    for (const cd& e : rho)
        p += std::norm(e);
    return p;
}

// Bloch vector of one qubit's reduced state (partial trace over the rest)
std::array<double, 3> QuantumRegister::bloch(int qubit) const
{
    const size_t m = bit(qubit);
    double p0 = 0, p1 = 0;
    cd c01 = 0;
    for (size_t i = 0; i < d; ++i)
    {
        if (i & m)
        {
            p1 += probability(i);
            continue;
        }
        p0 += probability(i);
        c01 += rho[i * d + (i | m)];
    }
    return { 2 * c01.real(), -2 * c01.imag(), p0 - p1 };
}
