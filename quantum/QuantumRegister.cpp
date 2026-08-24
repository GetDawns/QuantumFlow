#include "QuantumRegister.h"
#include <iostream>
#include "Gate.h"
#include <random>

QuantumRegister::QuantumRegister(int n)
{
  numQubits = n;
  amplitudes.resize(1 << n);
  amplitudes[0] = 1;
}

void QuantumRegister::print()
{
  for (size_t i = 0; i < amplitudes.size(); i++)
    {
      std::cout << "|" << i << "> "
                << "amplitude: " << amplitudes[i].real() << "+" << amplitudes[i].imag() << "i"
                << " probability: " << std::norm(amplitudes[i])
                << "\n";
    }

}


bool QuantumRegister::isNormalized()
{
  double total = 0.0;
  for (int i = 0; i < (int)amplitudes.size(); i++)
  {
    total += std::norm(amplitudes[i]);
  }
  return std::abs(total - 1.0) < 1e-9;
} 

void QuantumRegister::applyGate(const Gate& g)
{
    int size = amplitudes.size();
    std::vector<std::complex<double>> newAmplitudes(size, 0);
    for (int i = 0; i < size; i++)
    {
        for (int j = 0; j < size; j++)
        {
            newAmplitudes[i] += g.matrix[i][j] * amplitudes[j];
        }
    }
    amplitudes = newAmplitudes;
}

int QuantumRegister::measure()
{
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<double> distrib(0.0, 1.0);
    double r = distrib(gen);

    double cumulative = 0.0;
    int result = 0;
    for (int i = 0; i < (int)amplitudes.size(); i++)
    {
        cumulative += std::norm(amplitudes[i]);
        if (r < cumulative)
        {
          result = i;
          break;
        }
    }

    for (int i = 0; i < (int)amplitudes.size(); i++)
        amplitudes[i] = (i == result) ? 1 : 0;

  return result;
}
