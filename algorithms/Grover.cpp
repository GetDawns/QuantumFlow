#include "Grover.h"
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int groverSearch(int numQubits, int target)
{
  int size = 1 << numQubits;
  QuantumRegister qr(numQubits);

  //we apply H to every qubit 
  for (int i = 0; i < numQubits; i++)
  {
    qr.applyGate(Gate::tensorProduct(Gate::H(), i, numQubits));
  }

  //repeat oracle with diffusion sqrt(size) times
  int iterations = (int)std::round(M_PI / 4.0 * std::sqrt(size));
  for (int i = 0; i < iterations; i++)
  {
    //applying oracle 
    qr.applyGate(Gate::oracle(target, size));

    //applying difusion
    qr.applyGate(Gate::diffusion(size));
    
    return qr.measure();
  }
  
  //measure and return the result
  return qr.measure();
}
