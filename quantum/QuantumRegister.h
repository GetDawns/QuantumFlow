#pragma once
#include <vector>
#include <complex>
#include "Gate.h"

class QuantumRegister
{
public:
    std::vector<std::complex<double>> amplitudes;
    int numQubits;

    QuantumRegister(int n);
    void print();
    bool isNormalized();
    void applyGate(const Gate& g);
    int measure();
};
