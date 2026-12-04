# QuantumFlow

Quantum computer simulator with a Vulkan/ImGui frontend. It simulates qubits exactly (a full density matrix, not faked), applies gates and noise to them, runs real algorithms, and renders the state as a particle field so you can actually see it doing something instead of reading numbers off a terminal.

![QuantumFlow running a quantum Fourier transform](docs/screenshot.png)

Probability -> how many particles show up. Phase -> particle color. Lost coherence -> the color drains to gray.

Started out as just a state vector simulator (single qubit tests, bell pairs, grover's), then I bolted a Vulkan window + ImGui panel on top of it.

## what's actually in here

- 1 to 8 qubit register stored as a density matrix, so noise is exact instead of Monte Carlo
- gates: H, X, Y, Z, S, S†, T, T†, Rx/Ry/Rz with any angle, CNOT, CZ, SWAP, on any qubit you pick
- measurement of one qubit or the whole register (Born rule collapse; measuring half a Bell pair collapses the other half)
- algorithms: Bell pair, GHZ state, quantum Fourier transform, Grover's search (run it all at once or step one iteration at a time)
- noise that actually does something: depolarizing gate error, T1 relaxation and T2 dephasing running in real time
- metrics computed from the state: purity, fidelity against a noiseless run of the same circuit, measurement entropy, coherence
- a Bloch sphere per qubit (the vector shrinks when the qubit gets entangled or mixed)
- a circuit diagram of everything you've applied
- particle system tied to the live state; phase is measured relative to the most likely outcome, since a global phase isn't physical
- an in-app explanation panel ("What am I looking at?", F1) for anyone who doesn't already know what superposition/entanglement/collapse are

keyboard: `H X Y Z S T` apply a gate to the target qubit, `1-8` pick the target, `M` measures it, `R` resets, `F1` help.

## what's not done

- no undo, reset and rebuild the circuit instead
- no teleportation or Shor's yet
- 8 qubits max (256 basis states); past that the density matrix gets big and the particle ring gets unreadable

## building

need: vulkan sdk (1.3+), glfw3, cmake 3.20+, a c++20 compiler

```
git submodule update --init --recursive
cmake -B build
cmake --build build --config Release
```

on windows glfw3 is easiest through vcpkg: add `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake` to the first cmake line.

builds on linux (x11 or wayland, doesn't matter) and windows. debug builds turn on the vulkan validation layers, release builds don't.

run it:

```
./build/quantumflow                     # linux
build\Release\quantumflow.exe           # windows
quantumflow --qubits 5                  # start with a different register size
quantumflow --demo grover               # or open with an example: grover, bell, qft, noise
```

tests (simulator only, no gpu needed):

```
ctest --test-dir build -C Release --output-on-failure
```

## later

- teleportation / shor's at some point
- working on a QEC module now (stabilizer sim + surface codes), separate folder in this repo
