#pragma once
#include <string>
#include <vector>
#include "engine/ParticleSystem.h"
#include "quantum/Simulator.h"
#include "ui/Theme.h"

// Everything on screen. VulkanEngine owns the window and calls frame()
// between ImGui::NewFrame() and ImGui::Render().
class App
{
public:
    void init(float uiScale, int qubits);
    void frame(float dt);
    bool loadDemo(const std::string& name);

private:
    struct Rect
    {
        ImVec2 min, max;
        ImVec2 size() const { return ImVec2(max.x - min.x, max.y - min.y); }
    };

    enum Edge { EdgeTop = 1, EdgeBottom = 2, EdgeLeft = 4, EdgeRight = 8 };

    void topBar(const Rect& r);
    void statePanel(const Rect& r);
    void controlPanel(const Rect& r);
    void circuitPanel(const Rect& r);
    void canvas(const Rect& r, float dt);
    void helpWindow();
    void shortcuts();

    void beginPanel(const char* id, const Rect& r, bool scroll, int edges);
    void section(const char* title);
    void caption(const char* text);
    bool gateButton(const char* label, const ImVec4& family, const char* tooltip, ImVec2 size);
    void drawGateBox(ImDrawList* dl, ImVec2 center, ImVec2 size, const ImVec4& family, const char* label) const;
    float opWidth(const Op& op) const;
    bool qubitPicker(const char* id, int& value);
    void blochSphere(int qubit, float diameter);
    void metric(const char* label, const char* value, const char* tooltip);
    void textAt(ImDrawList* dl, ImFont* font, float size, ImVec2 center, ImU32 color, const char* text) const;

    void applyGate(const char* label, const Mat2& u);
    void measureAll();
    void setQubits(int n);
    void notify(std::string text);
    void computeStateView();
    std::string ket(size_t basis) const;
    float px(float v) const { return v * scale; }

    Simulator sim{ 3 };
    ParticleSystem particles;
    theme::Fonts fonts;
    float scale = 1.0f;

    int target = 0;
    int control = 1;
    float thetaPi = 0.5f;
    int groverTarget = 6;
    float gateErrorPct = 0.0f;
    float relaxRate = 0.0f;
    float dephaseRate = 0.0f;
    bool showHelp = false;
    bool hideZero = true; // only offered past 8 basis states

    std::string toast;
    float toastTime = 0.0f;
    size_t seenOps = 0;
    int scrollCircuit = 0;

    // per-frame view of the register, shared by the table, canvas and particles
    std::vector<double> probs;
    std::vector<double> phases;
    std::vector<double> coherenceWithRef;
    std::vector<ImVec4> colors;
    size_t mostLikely = 0;
};
