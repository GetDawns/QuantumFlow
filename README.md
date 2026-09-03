# QuantumFlow

Interactive quantum computing visualization engine — instead of reading a
wavefunction off a page, you watch it as a live particle field.

A qubit register is simulated for real (complex amplitudes, actual gate
matrices, Born-rule measurement) and rendered as particles: how many
particles cluster around a basis state shows its probability, and their
color shows its phase. Apply a Hadamard and watch superposition spread
across the field in real time; apply CNOT and watch two qubits lock
together.

---

## Status

This is a working prototype, not the full vision yet. Being upfront about
the gap:

### Implemented and working
- N-qubit state vector simulator (`quantum/QuantumRegister`, `quantum/Gate`)
  — real complex amplitudes, matrix-based gate application, Born-rule
  measurement with collapse
- Gates: Pauli-X, Pauli-Z, Hadamard, CNOT (any control/target pair, any
  register size), Grover oracle + diffusion operator
- Grover's search algorithm, both as a standalone function and live in the UI
- Real-time particle-field visualization: particle density encodes
  probability, particle color (via an HSV wheel) encodes phase
- Vulkan + GLFW + Dear ImGui desktop app with a control panel — apply
  gates, run Grover search, reset the register, watch live per-basis-state
  amplitude/probability bars
- Builds and runs on Linux (X11 and Wayland, auto-detected at startup) and
  is set up for Windows/MSVC too

### Not implemented yet (the vision / roadmap)
- Pauli-Y gate
- Per-qubit gate targeting — the H button currently applies to every qubit,
  X/Z apply to qubit 0 only, CNOT is wired to qubits 0→1. No qubit picker
  in the UI yet.
- Adjustable qubit count at runtime (currently fixed at 3, compiled in)
- A working noise/decoherence model — the sliders exist in the UI but
  aren't connected to the simulation yet, they're currently decorative
- Live Fidelity / Entropy / Coherence readouts — currently fixed placeholder
  text in the metrics panel, not computed from the actual quantum state
- Quantum teleportation, Quantum Fourier Transform, Shor's algorithm
- Entanglement-strength visualization, 3D camera exploration
- Quantum Error Correction module (in active development, see below)

---

## Tech stack

What's actually in the build, not what was originally planned:

- **C++20**, CMake 3.20+
- **Vulkan 1.3** via [vk-bootstrap](https://github.com/charles-lunarg/vk-bootstrap)
  for instance/device/swapchain setup, using dynamic rendering (no legacy
  render passes or framebuffers)
- **GLFW3** for windowing — platform auto-detected, not hardcoded
- **Dear ImGui** for both the control UI and the particle rendering itself.
  Particles are 2D immediate-mode circles drawn through ImGui's own Vulkan
  backend — there's no separate compute/vertex-shader particle pipeline or
  custom shader assets (yet)
- Hand-rolled `std::complex<double>` state vectors and gate matrices for
  the quantum math — no Eigen
- No GLM, no 3D scene — everything today is 2D screen space

## Project layout

```
QuantumFlow/
├── quantum/                  state vector, gates, measurement
│   ├── QuantumRegister.h/.cpp
│   └── Gate.h/.cpp
├── algorithms/
│   └── Grover.h/.cpp
├── engine/
│   ├── VulkanEngine.h/.cpp   window, Vulkan, ImGui panels, main loop
│   └── ParticleSystem.h/.cpp quantum state -> particle field
├── third_party/              vk-bootstrap, imgui (git submodules)
├── main.cpp
└── CMakeLists.txt
```

## Building & running

Prerequisites: a C++20 compiler, CMake 3.20+, the Vulkan SDK, the GLFW3
dev package, and git (for the submodules).

```
git submodule update --init --recursive
mkdir build && cd build
cmake ..
cmake --build . -j$(nproc)
./quantumflow
```

No platform-specific setup needed on Linux — GLFW picks X11 or Wayland on
its own.

### Controls
- **Left panel** — register/algorithm info and live per-basis-state
  amplitude & probability bars
- **Right panel** — gate buttons (Hadamard, Pauli-X, Pauli-Z, CNOT), Run
  Grover Search (searches for the configured target state), Reset Register
- Close the window to exit

---

## Design philosophy

Traditional quantum tools show `qubit → gate → measurement → number`.
QuantumFlow tries to show `quantum state → particle field → interactions →
observable behavior` instead — the state becomes something you watch
move, not just a vector you read numbers out of. That mapping (probability
→ density, phase → color) is the one idea worth keeping from the original
project pitch, and it's the part that's actually built and working today.

## Roadmap

**Near-term** — closing the gap between the UI and what it visually
implies: wire the noise/decoherence sliders to real Pauli error channels,
compute Fidelity/Entropy/Coherence live instead of showing fixed text, add
per-qubit gate targeting, make qubit count adjustable at runtime.

**Longer-term** — quantum teleportation and QFT/Shor visualizations,
entanglement-strength display, richer noise environments.

**Currently in progress** — a **Quantum Error Correction module**
(`qec/`), built as a new module in this same repo rather than a separate
project. It simulates QEC codes (starting with the 3-qubit repetition
code, working up to the surface code) using the stabilizer formalism, with
realistic physical noise models (Pauli channels, T1/T2-derived noise via
Pauli twirling) and Monte Carlo threshold analysis — sharing this
project's quantum primitives, and eventually its Vulkan/ImGui pipeline for
visualizing syndrome decoding live.
