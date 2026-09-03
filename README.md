# QuantumFlow

Quantum computer simulator with a Vulkan/ImGui frontend. It simulates qubits with real complex amplitudes (not faked), applies gates to them, runs Grover's search, and renders the state as a particle field so you can actually see it doing something instead of reading numbers off a terminal.

Probability -> how many particles show up. Phase -> particle color.

Started out as just a state vector simulator (single qubit tests, bell pairs, grover's), then I bolted a Vulkan window + ImGui panel on top of it.

## what's actually in here

- n-qubit register with real gate application + measurement (Born rule collapse)
- X, Z, H, CNOT gates, plus a Measure button that actually collapses the state
- Grover's search
- particle system tied to the live quantum state
- ImGui side panels: amplitude bars, gate buttons, run grover, reset register
- an in-app explanation panel ("What am I looking at?") walking through what the particle field means and what each button demonstrates - for anyone who doesn't already know what superposition/entanglement/collapse are

## what's not done

- no Y gate yet
- gate buttons only hit specific qubits right now (H does all of them, X/Z only qubit 0, CNOT is 0->1), no picker
- qubit count is hardcoded to 3
- the noise / decoherence sliders in the UI don't do anything yet, just there
- fidelity / entropy / coherence numbers in the left panel are placeholder text, not computed

## building

need: vulkan sdk, glfw3, cmake 3.20+, a c++20 compiler

```
git submodule update --init --recursive
mkdir build && cd build
cmake ..
cmake --build .
./quantumflow
```

builds on linux (x11 or wayland, doesn't matter) and windows.

## later

- wire up the noise sliders for real
- teleportation / QFT / shor's at some point
- working on a QEC module now (stabilizer sim + surface codes), separate folder in this repo
