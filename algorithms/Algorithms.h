#pragma once
#include "quantum/Simulator.h"

// Textbook circuits, built from the same gates the UI exposes so every step
// shows up on the circuit view and picks up gate noise like a manual gate would.
namespace algorithms
{
void bellPair(Simulator& sim, int a, int b);
void ghz(Simulator& sim);
void qft(Simulator& sim);

int groverIterations(int qubits);
void groverPrepare(Simulator& sim);
void groverIterate(Simulator& sim, size_t target);
void grover(Simulator& sim, size_t target);
}
