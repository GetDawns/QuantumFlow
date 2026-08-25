#include <iostream>
#include "quantum/QuantumRegister.h"
#include "quantum/Gate.h"
#include "algorithms/Grover.h"
#include "engine/VulkanEngine.h"


int main()
{
  VulkanEngine engine;
  engine.init();
  engine.run();
  engine.cleanup();
  return 0;

  // Test 1: X gate flips |0> to |1>
  QuantumRegister qr1(1);
  qr1.applyGate(Gate::X());
  qr1.print();
  if (std::norm(qr1.amplitudes[1]) > 0.99)
      std::cout << "[PASS] X gate flips |0> to |1>\n\n";
   else
       std::cout << "[FAIL] X gate\n\n";

    // Test 2: H gate creates superposition
    QuantumRegister qr2(1);
    qr2.applyGate(Gate::H());
    qr2.print();
    if (std::abs(std::norm(qr2.amplitudes[0]) - 0.5) < 1e-9)
        std::cout << "[PASS] H gate creates 50/50 superposition\n\n";
    else
        std::cout << "[FAIL] H gate\n\n";

    // Test 3: HH = Identity
    QuantumRegister qr3(1);
    qr3.applyGate(Gate::H());
    qr3.applyGate(Gate::H());
    qr3.print();
    if (std::norm(qr3.amplitudes[0]) > 0.99)
        std::cout << "[PASS] HH = Identity\n\n";
    else
        std::cout << "[FAIL] HH = Identity\n\n";

    // Test 4: Measurement statistics
    int zeros = 0;
    int ones = 0;
    for (int i = 0; i < 1000; i++)
    {
        QuantumRegister q(1);
        q.applyGate(Gate::H());
        int result = q.measure();
        if (result == 0) zeros++;
        else ones++;
    }
    std::cout << "Zeros: " << zeros << " Ones: " << ones << "\n";
    if (zeros > 400 && zeros < 600)
        std::cout << "[PASS] Measurement statistics converge\n";
    else
        std::cout << "[FAIL] Measurement statistics\n";
    
    QuantumRegister qr5(2);
    qr5.applyGate(Gate::tensorProduct(Gate::H(), 0, 2));
    qr5.applyGate(Gate::CNOT());
    qr5.print();
    if (std::norm(qr5.amplitudes[0]) > 0.49 && std::norm(qr5.amplitudes[3]) > 0.49)
        std::cout << "[PASS] Bell pair created\n";
    else
        std::cout << "[FAIL] Bell pair\n";

    //test 6: 3 qubit register
    QuantumRegister qr6(3);
    qr6.applyGate(Gate::tensorProduct(Gate::H(), 0, 3));
    qr6.applyGate(Gate::tensorProduct(Gate::H(), 1, 3));
    qr6.applyGate(Gate::tensorProduct(Gate::H(), 2, 3));
    qr6.print();
    if (std::abs(std::norm(qr6.amplitudes[0]) - 0.125) < 1e-9)
        std::cout << "[PASS] 3 qubit equal superposition\n";
    else
        std::cout << "[FAIL] 3 qubit superposition\n";


    // Test 7: Grover's algorithm
    std::cout << "\nGrover's algorithm searching for state 6 in 3 qubits:\n";
    int passCount = 0;
    for (int i = 0; i < 10; i++)
    {
      int found = groverSearch(3, 6);
      std::cout << "Found: " << found << "\n";
      if (found == 6) passCount++;
    }
    if (passCount >= 8)
        std::cout << "[PASS] Grover's algorithm\n";
    else
        std::cout << "[FAIL] Grover's algorithm\n";

  return 0;
}
