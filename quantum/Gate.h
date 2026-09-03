#pragma once
#include <complex>
#include <vector>

struct Gate
{
    std::vector<std::vector<std::complex<double>>> matrix;
    Gate(int size) : matrix(size, std::vector<std::complex<double>>(size, 0)) {}
    static Gate X();
    static Gate H();
    static Gate Z();
    static Gate CNOT();
    static Gate CNOT(int totalQubits, int control, int target);
    static Gate oracle(int target, int size);
    static Gate tensorProduct(const Gate& gate, int targetQubit, int totalQubits);
    static Gate diffusion(int size);
};

