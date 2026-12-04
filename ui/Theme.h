#pragma once
#include "imgui.h"

namespace theme
{
inline constexpr ImVec4 rgb(int r, int g, int b, float a = 1.0f)
{
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

inline constexpr ImVec4 Canvas = rgb(11, 13, 17);
inline constexpr ImVec4 Panel = rgb(18, 21, 27);
inline constexpr ImVec4 Raised = rgb(24, 28, 36);
inline constexpr ImVec4 Border = rgb(37, 43, 54);
inline constexpr ImVec4 Frame = rgb(28, 33, 42);
inline constexpr ImVec4 FrameHover = rgb(36, 42, 54);
inline constexpr ImVec4 FrameActive = rgb(44, 51, 66);
inline constexpr ImVec4 Text = rgb(227, 231, 238);
inline constexpr ImVec4 TextDim = rgb(139, 149, 167);
inline constexpr ImVec4 TextFaint = rgb(92, 101, 118);
inline constexpr ImVec4 Accent = rgb(110, 156, 255);
inline constexpr ImVec4 Good = rgb(76, 195, 138);
inline constexpr ImVec4 Warn = rgb(229, 180, 84);

// gate families, shared by the gate buttons and the circuit view
inline constexpr ImVec4 GateH = rgb(224, 122, 95);
inline constexpr ImVec4 GatePauli = rgb(96, 145, 240);
inline constexpr ImVec4 GatePhase = rgb(80, 181, 170);
inline constexpr ImVec4 GateRotation = rgb(160, 128, 235);
inline constexpr ImVec4 GateAlgo = rgb(206, 166, 92);
inline constexpr ImVec4 GateMeasure = rgb(139, 149, 167);

// respects ImGui's style alpha, so custom-drawn widgets dim inside BeginDisabled()
inline ImU32 u32(ImVec4 c, float alpha = 1.0f)
{
    c.w *= alpha * ImGui::GetStyle().Alpha;
    return ImGui::ColorConvertFloat4ToU32(c);
}

struct Fonts
{
    ImFont* ui = nullptr;
    ImFont* strong = nullptr;
    ImFont* mono = nullptr;
    bool unicode = false; // false when only ImGui's built-in font was found
};

Fonts loadFonts();
void apply(float scale);
}
