#include "App.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <numbers>
#include "algorithms/Algorithms.h"

namespace
{
constexpr int kMaxQubits = 8;
const char* const kPi = "\xCF\x80";

ImVec4 lerp(const ImVec4& a, const ImVec4& b, float t)
{
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

// hue = phase (phase 0 lands on the accent blue); fades to gray as coherence is lost
ImVec4 phaseColor(double phase, double coherence)
{
    float h = float(phase / (2 * std::numbers::pi)) + 0.615f;
    h -= std::floor(h);
    ImVec4 c(0, 0, 0, 1);
    ImGui::ColorConvertHSVtoRGB(h, 0.58f, 1.0f, c.x, c.y, c.z);
    return lerp(ImVec4(0.58f, 0.62f, 0.69f, 1.0f), c, float(std::clamp(coherence, 0.0, 1.0)));
}

ImVec4 familyOf(const std::string& label)
{
    if (label == "SWAP")
        return theme::GatePauli;
    switch (label.empty() ? ' ' : label[0])
    {
    case 'H': return theme::GateH;
    case 'X': case 'Y': case 'Z': return theme::GatePauli;
    case 'S': case 'T': case 'P': return theme::GatePhase;
    case 'R': return theme::GateRotation;
    case 'M': return theme::GateMeasure;
    default: return theme::GateAlgo;
    }
}

std::string phaseLabel(double phase)
{
    std::string s = gates::angleLabel(phase);
    if (s == "0" || s.find(kPi) != std::string::npos)
        return s;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f%s", phase / std::numbers::pi, kPi);
    return buf;
}

std::string format(const char* fmt, double v)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), fmt, v);
    return buf;
}
}

void App::init(float uiScale, int qubits)
{
    if (qubits != sim.qubits())
    {
        sim.resize(std::clamp(qubits, 1, kMaxQubits));
        target = 0;
        control = sim.qubits() > 1 ? 1 : 0;
        groverTarget = std::min(groverTarget, int(sim.state().dim()) - 1);
    }
    scale = uiScale;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    fonts = theme::loadFonts();
    io.FontDefault = fonts.ui;
    theme::apply(scale);
    ImGui::GetStyle().FontSizeBase = 15.0f;
    computeStateView();
}

// Example states for `quantumflow --demo <name>`
bool App::loadDemo(const std::string& name)
{
    sim.reset();
    if (name == "grover")
        algorithms::grover(sim, size_t(groverTarget));
    else if (name == "bell")
        algorithms::bellPair(sim, 0, 1);
    else if (name == "qft")
    {
        sim.gate("X", gates::X(), sim.qubits() - 1);
        algorithms::qft(sim);
    }
    else if (name == "noise")
    {
        gateErrorPct = 3.0f;
        dephaseRate = 0.25f;
        sim.noise = { gateErrorPct / 100.0, relaxRate, dephaseRate };
        algorithms::ghz(sim);
    }
    else
        return false;
    computeStateView();
    return true;
}

void App::frame(float dt)
{
    sim.noise = { gateErrorPct / 100.0, relaxRate, dephaseRate };
    sim.evolve(dt);
    computeStateView();
    shortcuts();

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 o = vp->WorkPos, s = vp->WorkSize;
    const float top = px(52);
    const float left = std::min(px(312), s.x * 0.28f);
    const float right = std::min(px(336), s.x * 0.30f);
    const float circuitH = std::clamp(px(124.0f + 34.0f * float(sim.qubits() - 1)), px(158), std::max(px(158), s.y * 0.40f));

    const Rect topR{ o, ImVec2(o.x + s.x, o.y + top) };
    const Rect leftR{ ImVec2(o.x, o.y + top), ImVec2(o.x + left, o.y + s.y) };
    const Rect rightR{ ImVec2(o.x + s.x - right, o.y + top), ImVec2(o.x + s.x, o.y + s.y) };
    const Rect circuitR{ ImVec2(o.x + left, o.y + s.y - circuitH), ImVec2(o.x + s.x - right, o.y + s.y) };
    const Rect canvasR{ ImVec2(o.x + left, o.y + top), ImVec2(o.x + s.x - right, o.y + s.y - circuitH) };

    canvas(canvasR, dt);
    topBar(topR);
    statePanel(leftR);
    controlPanel(rightR);
    circuitPanel(circuitR);
    if (showHelp)
        helpWindow();

    toastTime = std::max(0.0f, toastTime - dt);
}

// ---------------------------------------------------------------- state view

void App::computeStateView()
{
    const QuantumRegister& st = sim.state();
    const size_t d = st.dim();
    probs.resize(d);
    phases.assign(d, 0.0);
    coherenceWithRef.assign(d, 0.0);
    colors.resize(d);

    mostLikely = 0;
    for (size_t i = 0; i < d; ++i)
    {
        probs[i] = std::max(0.0, st.probability(i));
        if (probs[i] > probs[mostLikely] + 1e-12)
            mostLikely = i;
    }

    // Phase is only meaningful relative to another state, so everything is
    // measured against the most likely outcome: arg(rho[i][ref]). The same
    // element, normalized, says how much of that phase relation survived noise.
    const size_t ref = mostLikely;
    double best = -1;
    for (size_t i = 0; i < d; ++i)
    {
        if (i == ref)
            continue;
        const cd e = st.at(i, ref);
        phases[i] = std::arg(e);
        const double denom = std::sqrt(probs[i] * probs[ref]);
        coherenceWithRef[i] = denom > 1e-12 ? std::min(1.0, std::abs(e) / denom) : 0.0;
        if (probs[i] > 1e-9)
            best = std::max(best, coherenceWithRef[i]);
    }
    coherenceWithRef[ref] = best < 0 ? 1.0 : best;

    for (size_t i = 0; i < d; ++i)
        colors[i] = phaseColor(phases[i], coherenceWithRef[i]);
}

std::string App::ket(size_t basis) const
{
    std::string s = "|";
    for (int b = sim.qubits() - 1; b >= 0; --b)
        s += ((basis >> b) & 1) ? '1' : '0';
    s += fonts.unicode ? "⟩" : ">";
    return s;
}

// ---------------------------------------------------------------- actions

void App::applyGate(const char* label, const Mat2& u)
{
    sim.gate(label, u, target);
}

void App::measureAll()
{
    size_t result = 0;
    for (int q = 0; q < sim.qubits(); ++q)
        result = (result << 1) | size_t(sim.measure(q));
    notify("Measured " + ket(result));
}

void App::setQubits(int n)
{
    sim.resize(n);
    particles.clear();
    target = std::min(target, n - 1);
    control = n > 1 ? (target == 0 ? 1 : 0) : 0;
    groverTarget = std::min(groverTarget, (1 << n) - 1);
    notify(std::to_string(n) + (n == 1 ? " qubit" : " qubits") + ", register reset");
}

void App::notify(std::string text)
{
    toast = std::move(text);
    toastTime = 2.4f;
}

void App::shortcuts()
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt)
        return;
    auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };

    if (pressed(ImGuiKey_F1))
        showHelp = !showHelp;
    if (pressed(ImGuiKey_H)) applyGate("H", gates::H());
    if (pressed(ImGuiKey_X)) applyGate("X", gates::X());
    if (pressed(ImGuiKey_Y)) applyGate("Y", gates::Y());
    if (pressed(ImGuiKey_Z)) applyGate("Z", gates::Z());
    if (pressed(ImGuiKey_S)) applyGate("S", gates::S());
    if (pressed(ImGuiKey_T)) applyGate("T", gates::T());
    if (pressed(ImGuiKey_M))
        notify("Measured q" + std::to_string(target) + " = " + std::to_string(sim.measure(target)));
    if (pressed(ImGuiKey_R))
    {
        sim.reset();
        notify("Register reset");
    }
    for (int q = 0; q < sim.qubits(); ++q)
        if (pressed(ImGuiKey(ImGuiKey_1 + q)))
        {
            target = q;
            if (control == target)
                control = (target + 1) % sim.qubits();
        }
}

// ---------------------------------------------------------------- widgets

void App::beginPanel(const char* id, const Rect& r, bool scroll, int edges)
{
    ImGui::SetNextWindowPos(r.min);
    ImGui::SetNextWindowSize(r.size());
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (!scroll)
        flags |= ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin(id, nullptr, flags);
    ImGui::PopStyleVar();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(r.min, r.max, false);
    const ImU32 line = theme::u32(theme::Border);
    if (edges & EdgeTop) dl->AddLine(r.min, ImVec2(r.max.x, r.min.y), line);
    if (edges & EdgeBottom) dl->AddLine(ImVec2(r.min.x, r.max.y - 1), ImVec2(r.max.x, r.max.y - 1), line);
    if (edges & EdgeLeft) dl->AddLine(r.min, ImVec2(r.min.x, r.max.y), line);
    if (edges & EdgeRight) dl->AddLine(ImVec2(r.max.x - 1, r.min.y), ImVec2(r.max.x - 1, r.max.y), line);
    dl->PopClipRect();
}

// small caps-style label followed by a hairline to the right edge
void App::section(const char* title)
{
    ImGui::Dummy(ImVec2(0, px(6)));
    ImGui::PushFont(fonts.strong, 11.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::TextDim);
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    const ImVec2 a = ImGui::GetItemRectMax();
    const float midY = (ImGui::GetItemRectMin().y + a.y) * 0.5f;
    const float right = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x + px(10), midY), ImVec2(right, midY), theme::u32(theme::Border));
    ImGui::PopFont();
}

void App::caption(const char* text)
{
    ImGui::PushFont(nullptr, 13.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::TextDim);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void App::drawGateBox(ImDrawList* dl, ImVec2 c, ImVec2 size, const ImVec4& family, const char* label) const
{
    const ImVec2 a(c.x - size.x * 0.5f, c.y - size.y * 0.5f), b(c.x + size.x * 0.5f, c.y + size.y * 0.5f);
    dl->AddRectFilled(a, b, theme::u32(theme::Raised), px(4));
    dl->AddRectFilled(a, b, theme::u32(family, 0.18f), px(4));
    dl->AddRect(a, b, theme::u32(family, 0.85f), px(4), 0, px(1.2f));
    textAt(dl, fonts.strong, 13.5f, c, theme::u32(theme::Text), label);
}

bool App::gateButton(const char* label, const ImVec4& family, const char* tooltip, ImVec2 size)
{
    const bool pressed = ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, theme::u32(theme::Frame), px(4));
    dl->AddRectFilled(a, b, theme::u32(family, held ? 0.30f : hovered ? 0.20f : 0.10f), px(4));
    dl->AddRect(a, b, theme::u32(family, hovered ? 0.95f : 0.45f), px(4), 0, px(1.0f));
    textAt(dl, fonts.strong, 14.0f, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), theme::u32(theme::Text), label);
    if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(px(300));
        ImGui::TextUnformatted(tooltip);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    return pressed;
}

bool App::qubitPicker(const char* id, int& value)
{
    ImGui::PushID(id);
    const int n = sim.qubits();
    const float gap = px(4);
    const float w = (ImGui::GetContentRegionAvail().x - gap * float(n - 1)) / float(n);
    bool changed = false;
    for (int q = 0; q < n; ++q)
    {
        if (q > 0)
            ImGui::SameLine(0, gap);
        char label[8];
        std::snprintf(label, sizeof(label), "q%d", q);
        if (ImGui::InvisibleButton(label, ImVec2(w, px(28))))
        {
            changed = value != q;
            value = q;
        }
        const bool selected = value == q;
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, theme::u32(selected ? theme::Accent : hovered ? theme::FrameHover : theme::Frame, selected ? 0.22f : 1.0f), px(4));
        if (selected)
            dl->AddRect(a, b, theme::u32(theme::Accent, 0.9f), px(4), 0, px(1.0f));
        textAt(dl, fonts.mono, 13.0f, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f),
            theme::u32(selected ? theme::Text : theme::TextDim), label);
    }
    ImGui::PopID();
    return changed;
}

void App::metric(const char* label, const char* value, const char* tooltip)
{
    ImGui::PushStyleColor(ImGuiCol_Text, theme::TextDim);
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::SameLine();
    ImGui::PushFont(fonts.mono, 14.0f);
    const float w = ImGui::CalcTextSize(value).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w);
    ImGui::TextUnformatted(value);
    ImGui::PopFont();
}

void App::textAt(ImDrawList* dl, ImFont* font, float size, ImVec2 center, ImU32 color, const char* text) const
{
    const float pixels = size * scale;
    const ImVec2 ts = font->CalcTextSizeA(pixels, FLT_MAX, 0.0f, text);
    dl->AddText(font, pixels, ImVec2(std::floor(center.x - ts.x * 0.5f), std::floor(center.y - ts.y * 0.5f)), color, text);
}

// ---------------------------------------------------------------- top bar

void App::topBar(const Rect& r)
{
    beginPanel("##top", r, false, EdgeBottom);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float midY = (r.min.y + r.max.y) * 0.5f;

    // mark: two crossed orbits around a nucleus
    const ImVec2 c(r.min.x + px(30), midY);
    dl->AddEllipse(c, ImVec2(px(11), px(4.5f)), theme::u32(theme::Accent), 0.55f, 40, px(1.5f));
    dl->AddEllipse(c, ImVec2(px(11), px(4.5f)), theme::u32(theme::Accent), -0.55f, 40, px(1.5f));
    dl->AddCircleFilled(c, px(2.6f), theme::u32(theme::Text));

    const float titlePx = 16.5f * scale;
    const ImVec2 titleSize = fonts.strong->CalcTextSizeA(titlePx, FLT_MAX, 0, "QuantumFlow");
    dl->AddText(fonts.strong, titlePx, ImVec2(r.min.x + px(52), std::floor(midY - titleSize.y * 0.5f)), theme::u32(theme::Text), "QuantumFlow");
    const float subPx = 13.0f * scale;
    const char* sub = "Quantum circuit simulator";
    const ImVec2 subSize = fonts.ui->CalcTextSizeA(subPx, FLT_MAX, 0, sub);
    dl->AddText(fonts.ui, subPx, ImVec2(r.min.x + px(64) + titleSize.x, std::floor(midY - subSize.y * 0.5f)), theme::u32(theme::TextFaint), sub);

    // right side: status chips, then help
    const float helpW = px(84), helpH = px(30);
    ImGui::SetCursorScreenPos(ImVec2(r.max.x - px(16) - helpW, midY - helpH * 0.5f));
    if (gateButton("Help  F1", theme::TextDim, nullptr, ImVec2(helpW, helpH)))
        showHelp = !showHelp;

    float x = r.max.x - px(32) - helpW;
    auto chip = [&](const std::string& text, const ImVec4& color, bool dot)
    {
        const float tp = 12.5f * scale;
        const ImVec2 ts = fonts.ui->CalcTextSizeA(tp, FLT_MAX, 0, text.c_str());
        const float w = ts.x + px(dot ? 30.0f : 20.0f);
        const ImVec2 a(x - w, midY - px(12)), b(x, midY + px(12));
        dl->AddRectFilled(a, b, theme::u32(theme::Raised), px(12));
        dl->AddRect(a, b, theme::u32(theme::Border), px(12));
        float tx = a.x + px(10);
        if (dot)
        {
            dl->AddCircleFilled(ImVec2(a.x + px(13), midY), px(3.5f), theme::u32(color));
            tx += px(10);
        }
        dl->AddText(fonts.ui, tp, ImVec2(tx, std::floor(midY - ts.y * 0.5f)), theme::u32(dot ? theme::Text : theme::TextDim), text.c_str());
        x = a.x - px(8);
    };

    char fps[32];
    std::snprintf(fps, sizeof(fps), "%.0f fps", ImGui::GetIO().Framerate);
    chip(fps, theme::TextDim, false);
    const bool noisy = gateErrorPct > 0 || relaxRate > 0 || dephaseRate > 0;
    chip(noisy ? "Noise on" : "Noiseless", noisy ? theme::Warn : theme::Good, true);
    chip(std::to_string(sim.qubits()) + (sim.qubits() == 1 ? " qubit  \xC2\xB7  " : " qubits  \xC2\xB7  ") +
        std::to_string(sim.state().dim()) + " basis states", theme::TextDim, false);

    ImGui::End();
}

// ---------------------------------------------------------------- left: state, metrics, qubits

void App::statePanel(const Rect& r)
{
    beginPanel("##state", r, true, EdgeRight);

    section("STATE");
    if (probs.size() > 8)
        ImGui::Checkbox("Hide zero-probability states", &hideZero);

    std::vector<size_t> rows;
    for (size_t i = 0; i < probs.size(); ++i)
        if (!hideZero || probs.size() <= 8 || probs[i] > 5e-5)
            rows.push_back(i);

    ImGui::PushFont(fonts.mono, 13.5f);
    const float ketW = ImGui::CalcTextSize(ket(0).c_str()).x;
    const float lineH = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float rowH = lineH + ImGui::GetStyle().CellPadding.y * 2;
    const float tableH = std::min(rowH * float(rows.size() + 1) + px(6), px(330));

    const ImGuiTableFlags tf = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_NoPadOuterX;
    if (ImGui::BeginTable("states", 3, tf, ImVec2(0, tableH)))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("BASIS", ImGuiTableColumnFlags_WidthFixed, ketW + px(6));
        ImGui::TableSetupColumn("PROBABILITY", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("PHASE", ImGuiTableColumnFlags_WidthFixed, px(62));
        ImGui::PushFont(fonts.strong, 11.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::TextFaint);
        ImGui::TableHeadersRow();
        ImGui::PopStyleColor();
        ImGui::PopFont();

        ImGuiListClipper clipper;
        clipper.Begin(int(rows.size()), rowH);
        while (clipper.Step())
            for (int k = clipper.DisplayStart; k < clipper.DisplayEnd; ++k)
            {
                const size_t i = rows[size_t(k)];
                const double p = probs[i];
                const bool zero = p < 5e-5;
                ImGui::TableNextRow(ImGuiTableRowFlags_None, rowH);

                ImGui::TableSetColumnIndex(0);
                ImGui::PushFont(fonts.mono, 13.5f);
                ImGui::PushStyleColor(ImGuiCol_Text, zero ? theme::TextFaint : theme::Text);
                ImGui::TextUnformatted(ket(i).c_str());
                ImGui::PopStyleColor();

                ImGui::TableSetColumnIndex(1);
                const std::string pct = format(p >= 0.001 ? "%.1f%%" : "%.2f%%", p * 100);
                const float pctW = ImGui::CalcTextSize("100.0%").x;
                const ImVec2 cur = ImGui::GetCursorScreenPos();
                const float avail = ImGui::GetContentRegionAvail().x;
                const float barW = std::max(px(10), avail - pctW - px(10));
                const float cy = cur.y + lineH * 0.5f;
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(ImVec2(cur.x, cy - px(3)), ImVec2(cur.x + barW, cy + px(3)), theme::u32(theme::Frame), px(3));
                if (!zero)
                    dl->AddRectFilled(ImVec2(cur.x, cy - px(3)), ImVec2(cur.x + std::max(px(2), barW * float(p)), cy + px(3)), theme::u32(colors[i]), px(3));
                const float tw = ImGui::CalcTextSize(pct.c_str()).x;
                ImGui::SetCursorScreenPos(ImVec2(cur.x + avail - tw, cur.y));
                ImGui::PushStyleColor(ImGuiCol_Text, zero ? theme::TextFaint : theme::TextDim);
                ImGui::TextUnformatted(pct.c_str());
                ImGui::PopStyleColor();

                ImGui::TableSetColumnIndex(2);
                const bool hasPhase = !zero && (i == mostLikely || coherenceWithRef[i] > 0.02);
                if (hasPhase)
                {
                    const ImVec2 pc = ImGui::GetCursorScreenPos();
                    dl->AddCircleFilled(ImVec2(pc.x + px(5), pc.y + lineH * 0.5f), px(4.5f), theme::u32(colors[i]));
                    ImGui::SetCursorScreenPos(ImVec2(pc.x + px(15), pc.y));
                    ImGui::PushStyleColor(ImGuiCol_Text, theme::TextDim);
                    ImGui::TextUnformatted(phaseLabel(phases[i]).c_str());
                    ImGui::PopStyleColor();
                }
                else
                    ImGui::TextDisabled("-");
                ImGui::PopFont();
            }
        ImGui::EndTable();
    }

    section("METRICS");
    const double fidelity = sim.fidelity();
    metric("Purity", format("%.3f", sim.state().purity()).c_str(),
        "Tr(\xCF\x81\xC2\xB2). 1 for a pure state, 1/2^n when completely mixed.");
    metric("Fidelity", std::isnan(fidelity) ? "n/a" : format("%.3f", fidelity).c_str(),
        "Overlap with a noiseless run of the same circuit and measurement results.");
    metric("Entropy", format("%.3f bits", sim.entropyBits()).c_str(),
        "Shannon entropy of the measurement outcomes. 0 when one outcome is certain, n bits when all are equally likely.");
    metric("Coherence", format("%.1f%%", sim.coherence() * 100).c_str(),
        "l1-norm of the off-diagonal density matrix entries, scaled to its maximum. This is what noise eats.");

    section("QUBITS");
    const float gap = px(8);
    const int perRow = (sim.qubits() <= 2 || sim.qubits() == 4) ? 2 : 3;
    const float diameter = (ImGui::GetContentRegionAvail().x - gap * float(perRow - 1)) / float(perRow);
    for (int q = 0; q < sim.qubits(); ++q)
    {
        if (q % perRow)
            ImGui::SameLine(0, gap);
        blochSphere(q, diameter);
    }

    ImGui::End();
}

void App::blochSphere(int qubit, float diameter)
{
    ImGui::PushID(qubit);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float labelH = px(30);
    ImGui::InvisibleButton("bloch", ImVec2(diameter, diameter + labelH));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p1(p0.x + diameter, p0.y + diameter + labelH);
    dl->AddRectFilled(p0, p1, theme::u32(theme::Raised), px(6));
    dl->AddRect(p0, p1, theme::u32(theme::Border), px(6));

    const ImVec2 c(p0.x + diameter * 0.5f, p0.y + diameter * 0.53f);
    const float R = diameter * 0.34f;
    const double az = 30.0 * std::numbers::pi / 180, el = 18.0 * std::numbers::pi / 180;
    auto depthOf = [&](double x, double y, double z) { return (x * std::cos(az) + y * std::sin(az)) * std::cos(el) + z * std::sin(el); };
    auto proj = [&](double x, double y, double z)
    {
        const double sx = -x * std::sin(az) + y * std::cos(az);
        const double toward = x * std::cos(az) + y * std::sin(az);
        const double up = z * std::cos(el) - toward * std::sin(el);
        return ImVec2(c.x + R * float(sx), c.y - R * float(up));
    };

    dl->AddCircleFilled(c, R, theme::u32(theme::Panel), 64);
    // equator: dashed behind the sphere, solid in front
    const int segs = 72;
    for (int k = 0; k < segs; ++k)
    {
        const double t0 = 2 * std::numbers::pi * k / segs, t1 = 2 * std::numbers::pi * (k + 1) / segs;
        const bool back = depthOf(std::cos(t0), std::sin(t0), 0) < 0;
        if (back && (k % 2))
            continue;
        dl->AddLine(proj(std::cos(t0), std::sin(t0), 0), proj(std::cos(t1), std::sin(t1), 0),
            theme::u32(back ? theme::Border : theme::TextFaint, back ? 1.0f : 0.7f), px(1));
    }
    dl->AddLine(proj(0, 0, -1), proj(0, 0, 1), theme::u32(theme::Border), px(1));
    dl->AddLine(proj(-1, 0, 0), proj(1, 0, 0), theme::u32(theme::Border), px(1));
    dl->AddLine(proj(0, -1, 0), proj(0, 1, 0), theme::u32(theme::Border), px(1));
    dl->AddCircle(c, R, theme::u32(theme::TextFaint, 0.8f), 64, px(1.2f));

    const std::string k0 = fonts.unicode ? "|0⟩" : "|0>";
    const std::string k1 = fonts.unicode ? "|1⟩" : "|1>";
    textAt(dl, fonts.mono, 11.0f, ImVec2(c.x, c.y - R - px(10)), theme::u32(theme::TextDim), k0.c_str());
    textAt(dl, fonts.mono, 11.0f, ImVec2(c.x, c.y + R + px(10)), theme::u32(theme::TextDim), k1.c_str());
    const ImVec2 xLabel = proj(1.28, 0, 0), yLabel = proj(0, 1.25, 0);
    textAt(dl, fonts.mono, 10.5f, xLabel, theme::u32(theme::TextFaint), "x");
    textAt(dl, fonts.mono, 10.5f, yLabel, theme::u32(theme::TextFaint), "y");

    const auto b = sim.state().bloch(qubit);
    const double len = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
    const ImVec2 tip = proj(b[0], b[1], b[2]);
    if (len > 0.02)
    {
        const ImVec2 foot = proj(b[0], b[1], 0);
        dl->AddLine(c, foot, theme::u32(theme::Accent, 0.30f), px(1));
        dl->AddLine(foot, tip, theme::u32(theme::Accent, 0.30f), px(1));
        dl->AddLine(c, tip, theme::u32(theme::Accent), px(2.2f));
        dl->AddCircleFilled(tip, px(3.8f), theme::u32(theme::Accent));
    }
    else
        dl->AddCircle(c, px(3.8f), theme::u32(theme::Accent), 16, px(1.5f));

    // label row
    char name[8];
    std::snprintf(name, sizeof(name), "q%d", qubit);
    const float ly = p1.y - labelH * 0.5f;
    const float namePx = 13.5f * scale;
    const ImVec2 ns = fonts.strong->CalcTextSizeA(namePx, FLT_MAX, 0, name);
    dl->AddText(fonts.strong, namePx, ImVec2(p0.x + px(10), std::floor(ly - ns.y * 0.5f)), theme::u32(theme::Text), name);
    if (len < 0.98)
    {
        const bool pure = sim.state().purity() > 0.999;
        const char* tag = pure ? "entangled" : "mixed";
        const float tagPx = 11.5f * scale;
        const ImVec2 ts = fonts.ui->CalcTextSizeA(tagPx, FLT_MAX, 0, tag);
        dl->AddText(fonts.ui, tagPx, ImVec2(p1.x - px(10) - ts.x, std::floor(ly - ts.y * 0.5f)),
            theme::u32(pure ? theme::Warn : theme::TextDim), tag);
    }

    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::PushFont(fonts.mono, 13.0f);
        ImGui::Text("x %+.3f\ny %+.3f\nz %+.3f\n|r| %.3f", b[0], b[1], b[2], len);
        ImGui::PopFont();
        ImGui::PushTextWrapPos(px(260));
        ImGui::TextDisabled("Bloch vector of this qubit on its own. Length 1 means a pure state; shorter means it is entangled with the other qubits or mixed by noise.");
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopID();
}

// ---------------------------------------------------------------- right: controls

void App::controlPanel(const Rect& r)
{
    beginPanel("##controls", r, true, EdgeLeft);
    const int n = sim.qubits();
    const float gap = px(6);
    const float full = ImGui::GetContentRegionAvail().x;
    const float w4 = (full - 3 * gap) / 4, w3 = (full - 2 * gap) / 3, w2 = (full - gap) / 2;
    const float h = px(32);

    section("REGISTER");
    int qubits = n;
    ImGui::SetNextItemWidth(full - w3 - gap);
    if (ImGui::SliderInt("##qubits", &qubits, 1, kMaxQubits, qubits == 1 ? "%d qubit" : "%d qubits") && qubits != n)
        setQubits(qubits);
    ImGui::SameLine(0, gap);
    if (gateButton("Reset", theme::TextDim, "Back to |00...0⟩ and clear the circuit.  Key: R", ImVec2(w3, ImGui::GetFrameHeight())))
    {
        sim.reset();
        notify("Register reset");
    }

    section("TARGET QUBIT");
    if (qubitPicker("target", target) && target == control)
        control = (target + 1) % n;

    section("SINGLE-QUBIT GATES");
    struct G { const char* label; const char* plain; Mat2 (*make)(); ImVec4 family; const char* tip; };
    static const G single[] = {
        { "H", "H", gates::H, theme::GateH, "Hadamard. Sends |0⟩ to an equal superposition of |0⟩ and |1⟩.  Key: H" },
        { "X", "X", gates::X, theme::GatePauli, "Pauli-X. Bit flip, the quantum NOT.  Key: X" },
        { "Y", "Y", gates::Y, theme::GatePauli, "Pauli-Y. Bit flip and phase flip together.  Key: Y" },
        { "Z", "Z", gates::Z, theme::GatePauli, "Pauli-Z. Flips the phase of |1⟩.  Key: Z" },
        { "S", "S", gates::S, theme::GatePhase, "S. Quarter-turn phase on |1⟩ (square root of Z).  Key: S" },
        { "S\xE2\x80\xA0", "Sdg", gates::Sdg, theme::GatePhase, "S-dagger. Undoes S." },
        { "T", "T", gates::T, theme::GatePhase, "T. Eighth-turn phase on |1⟩ (square root of S).  Key: T" },
        { "T\xE2\x80\xA0", "Tdg", gates::Tdg, theme::GatePhase, "T-dagger. Undoes T." },
    };
    for (int k = 0; k < 8; ++k)
    {
        if (k % 4)
            ImGui::SameLine(0, gap);
        const char* label = fonts.unicode ? single[k].label : single[k].plain;
        if (gateButton(label, single[k].family, single[k].tip, ImVec2(w4, h)))
            applyGate(label, single[k].make());
    }

    section("ROTATION");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##theta", &thetaPi, -1.0f, 1.0f, "\xCE\xB8 = %.3f\xCF\x80");
    const double theta = double(thetaPi) * std::numbers::pi;
    struct Rot { const char* name; Mat2 (*make)(double); const char* tip; };
    static const Rot rots[] = {
        { "Rx", gates::Rx, "Rotate by \xCE\xB8 around the x axis of the Bloch sphere." },
        { "Ry", gates::Ry, "Rotate by \xCE\xB8 around the y axis. Ry(\xCF\x80/2) is a real-valued Hadamard." },
        { "Rz", gates::Rz, "Rotate by \xCE\xB8 around the z axis. Changes phase only, never probabilities." },
    };
    for (int k = 0; k < 3; ++k)
    {
        if (k)
            ImGui::SameLine(0, gap);
        if (gateButton(rots[k].name, theme::GateRotation, rots[k].tip, ImVec2(w3, h)))
            sim.gate(std::string(rots[k].name) + "(" + gates::angleLabel(theta) + ")", rots[k].make(theta), target);
    }

    section("TWO-QUBIT GATES");
    if (n > 1)
    {
        caption("Control qubit");
        if (qubitPicker("control", control) && control == target)
            target = (control + 1) % n;
    }
    else
        caption("Add a second qubit to use these.");
    ImGui::BeginDisabled(n < 2);
    if (gateButton("CNOT", theme::GatePauli, "Flips the target when the control is |1⟩. H then CNOT makes a Bell pair.", ImVec2(w3, h)))
        sim.controlled("X", gates::X(), control, target);
    ImGui::SameLine(0, gap);
    if (gateButton("CZ", theme::GatePhase, "Flips the phase of |11⟩. Symmetric: control and target are interchangeable.", ImVec2(w3, h)))
        sim.controlled("Z", gates::Z(), control, target);
    ImGui::SameLine(0, gap);
    if (gateButton("SWAP", theme::GatePauli, "Exchanges the states of the control and target qubits.", ImVec2(w3, h)))
        sim.swap(control, target);
    ImGui::EndDisabled();

    section("MEASUREMENT");
    char measureLabel[24];
    std::snprintf(measureLabel, sizeof(measureLabel), "Measure q%d", target);
    if (gateButton(measureLabel, theme::GateMeasure, "Measure the target qubit and collapse the register.  Key: M", ImVec2(w2, h)))
        notify("Measured q" + std::to_string(target) + " = " + std::to_string(sim.measure(target)));
    ImGui::SameLine(0, gap);
    if (gateButton("Measure all", theme::GateMeasure, "Measure every qubit. The register collapses to one basis state.", ImVec2(w2, h)))
        measureAll();

    section("ALGORITHMS");
    ImGui::BeginDisabled(n < 2);
    if (gateButton("Bell pair", theme::GateAlgo, "H on the control, then CNOT onto the target.", ImVec2(w3, h)))
        algorithms::bellPair(sim, control, target);
    ImGui::SameLine(0, gap);
    if (gateButton("GHZ", theme::GateAlgo, "Entangles every qubit: (|00...0⟩ + |11...1⟩) / sqrt 2.", ImVec2(w3, h)))
        algorithms::ghz(sim);
    ImGui::EndDisabled();
    ImGui::SameLine(0, gap);
    if (gateButton("QFT", theme::GateAlgo, "Quantum Fourier transform on the whole register. Try X on the last qubit first.", ImVec2(w3, h)))
        algorithms::qft(sim);

    ImGui::Dummy(ImVec2(0, px(2)));
    ImGui::BeginDisabled(n < 2);
    caption("Grover search target");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushFont(fonts.mono, 14.0f);
    if (ImGui::BeginCombo("##grover", ket(size_t(groverTarget)).c_str()))
    {
        for (int i = 0; i < (1 << n); ++i)
            if (ImGui::Selectable(ket(size_t(i)).c_str(), i == groverTarget))
                groverTarget = i;
        ImGui::EndCombo();
    }
    ImGui::PopFont();
    if (gateButton("Step", theme::GateAlgo, "One Grover iteration (oracle + diffusion) on the current state. Start from H on every qubit.", ImVec2(w2, h)))
        algorithms::groverIterate(sim, size_t(groverTarget));
    ImGui::SameLine(0, gap);
    if (gateButton("Run search", theme::Accent, "Reset, prepare a uniform superposition and run the optimal number of iterations.", ImVec2(w2, h)))
    {
        algorithms::grover(sim, size_t(groverTarget));
        const int it = algorithms::groverIterations(n);
        notify("Grover: " + std::to_string(it) + (it == 1 ? " iteration toward " : " iterations toward ") + ket(size_t(groverTarget)));
    }
    char optimal[64];
    std::snprintf(optimal, sizeof(optimal), "%d iteration%s is optimal for %d states.", algorithms::groverIterations(n),
        algorithms::groverIterations(n) == 1 ? "" : "s", 1 << n);
    caption(optimal);
    ImGui::EndDisabled();

    section("NOISE");
    caption("Gate error (depolarizing, after every gate)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##gateError", &gateErrorPct, 0.0f, 10.0f, gateErrorPct > 0 ? "%.1f%%" : "off");
    caption("Relaxation T1 (decay toward |0⟩)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##relax", &relaxRate, 0.0f, 2.0f, relaxRate > 0 ? "%.2f / s" : "off");
    caption("Dephasing T2 (phase information lost)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##dephase", &dephaseRate, 0.0f, 2.0f, dephaseRate > 0 ? "%.2f / s" : "off");
    ImGui::Dummy(ImVec2(0, px(4)));

    ImGui::End();
}

// ---------------------------------------------------------------- bottom: circuit

float App::opWidth(const Op& op) const
{
    switch (op.kind)
    {
    case Op::Kind::Gate:
        return std::max(px(30), fonts.strong->CalcTextSizeA(13.5f * scale, FLT_MAX, 0, op.label.c_str()).x + px(16));
    case Op::Kind::Controlled:
        if (op.label == "X" || op.label == "Z")
            return px(24);
        return std::max(px(30), fonts.strong->CalcTextSizeA(13.5f * scale, FLT_MAX, 0, op.label.c_str()).x + px(16));
    case Op::Kind::Swap: return px(20);
    case Op::Kind::Oracle:
    case Op::Kind::Diffusion: return px(64);
    case Op::Kind::Measure: return px(30);
    }
    return px(30);
}

void App::circuitPanel(const Rect& r)
{
    beginPanel("##circuit", r, false, EdgeTop);
    const auto& ops = sim.circuit();
    const int n = sim.qubits();

    ImGui::PushFont(fonts.strong, 11.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::TextDim);
    ImGui::TextUnformatted("CIRCUIT");
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::SameLine(0, px(12));
    ImGui::PushFont(nullptr, 13.0f);
    ImGui::TextDisabled("%zu operation%s", ops.size(), ops.size() == 1 ? "" : "s");
    ImGui::PopFont();
    ImGui::SameLine();
    const float clearW = px(64);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - clearW);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - px(4));
    ImGui::BeginDisabled(ops.empty());
    if (gateButton("Clear", theme::TextDim, "Reset the register and clear the circuit.", ImVec2(clearW, px(24))))
        sim.reset();
    ImGui::EndDisabled();

    // ASAP layout: each op goes in the first column free on every wire it spans
    std::vector<int> column(ops.size());
    std::vector<float> colW;
    std::vector<int> nextFree(size_t(n), 0);
    for (size_t k = 0; k < ops.size(); ++k)
    {
        const Op& op = ops[k];
        int lo = 0, hi = n - 1;
        if (op.kind == Op::Kind::Gate || op.kind == Op::Kind::Measure)
            lo = hi = op.target;
        else if (op.kind == Op::Kind::Controlled || op.kind == Op::Kind::Swap)
        {
            lo = std::min(op.control, op.target);
            hi = std::max(op.control, op.target);
        }
        int c = 0;
        for (int q = lo; q <= hi; ++q)
            c = std::max(c, nextFree[size_t(q)]);
        for (int q = lo; q <= hi; ++q)
            nextFree[size_t(q)] = c + 1;
        column[k] = c;
        if (colW.size() <= size_t(c))
            colW.resize(size_t(c) + 1, px(46));
        colW[size_t(c)] = std::max(colW[size_t(c)], opWidth(op) + px(16));
    }
    std::vector<float> colX(colW.size() + 1, 0.0f);
    for (size_t c = 0; c < colW.size(); ++c)
        colX[c + 1] = colX[c] + colW[c];

    ImGui::Dummy(ImVec2(0, px(2)));
    ImGui::BeginChild("##wires", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    const float labelW = px(54), wireGap = px(34), top = px(20);
    const float contentW = std::max(ImGui::GetContentRegionAvail().x, labelW + colX.back() + px(40));
    const float contentH = top * 2 + wireGap * float(n - 1);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(contentW, contentH));

    if (ops.size() != seenOps)
    {
        seenOps = ops.size();
        scrollCircuit = 2; // content width updates a frame late
    }
    if (scrollCircuit > 0)
    {
        ImGui::SetScrollX(ImGui::GetScrollMaxX());
        --scrollCircuit;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    auto wireY = [&](int q) { return o.y + top + wireGap * float(q); };
    for (int q = 0; q < n; ++q)
        dl->AddLine(ImVec2(o.x + labelW - px(14), wireY(q)), ImVec2(o.x + contentW - px(10), wireY(q)), theme::u32(theme::Border), px(1.2f));
    if (ops.empty())
        textAt(dl, fonts.ui, 13.0f, ImVec2(o.x + labelW + (contentW - labelW) * 0.5f, o.y + contentH * 0.5f),
            theme::u32(theme::TextFaint), "Apply a gate to start building a circuit");

    for (size_t k = 0; k < ops.size(); ++k)
    {
        const Op& op = ops[k];
        const size_t c = size_t(column[k]);
        const float cx = o.x + labelW + colX[c] + colW[c] * 0.5f;
        const ImVec4 fam = familyOf(op.label);
        const ImVec2 box(opWidth(op), px(26));
        switch (op.kind)
        {
        case Op::Kind::Gate:
            drawGateBox(dl, ImVec2(cx, wireY(op.target)), box, fam, op.label.c_str());
            break;
        case Op::Kind::Controlled:
        {
            const float yc = wireY(op.control), yt = wireY(op.target);
            dl->AddLine(ImVec2(cx, yc), ImVec2(cx, yt), theme::u32(fam), px(1.6f));
            dl->AddCircleFilled(ImVec2(cx, yc), px(4.8f), theme::u32(fam));
            if (op.label == "X")
            {
                const float rr = px(10);
                dl->AddCircleFilled(ImVec2(cx, yt), rr, theme::u32(theme::Raised));
                dl->AddCircle(ImVec2(cx, yt), rr, theme::u32(fam), 32, px(1.6f));
                dl->AddLine(ImVec2(cx - rr, yt), ImVec2(cx + rr, yt), theme::u32(fam), px(1.6f));
                dl->AddLine(ImVec2(cx, yt - rr), ImVec2(cx, yt + rr), theme::u32(fam), px(1.6f));
            }
            else if (op.label == "Z")
                dl->AddCircleFilled(ImVec2(cx, yt), px(4.8f), theme::u32(fam));
            else
                drawGateBox(dl, ImVec2(cx, yt), box, fam, op.label.c_str());
            break;
        }
        case Op::Kind::Swap:
        {
            const float ya = wireY(op.target), yb = wireY(op.control), s = px(5.5f);
            dl->AddLine(ImVec2(cx, ya), ImVec2(cx, yb), theme::u32(fam), px(1.6f));
            for (float y : { ya, yb })
            {
                dl->AddLine(ImVec2(cx - s, y - s), ImVec2(cx + s, y + s), theme::u32(fam), px(2));
                dl->AddLine(ImVec2(cx - s, y + s), ImVec2(cx + s, y - s), theme::u32(fam), px(2));
            }
            break;
        }
        case Op::Kind::Oracle:
        case Op::Kind::Diffusion:
        {
            const ImVec2 a(cx - box.x * 0.5f, wireY(0) - px(14)), b(cx + box.x * 0.5f, wireY(n - 1) + px(14));
            dl->AddRectFilled(a, b, theme::u32(theme::Raised), px(4));
            dl->AddRectFilled(a, b, theme::u32(fam, 0.18f), px(4));
            dl->AddRect(a, b, theme::u32(fam, 0.85f), px(4), 0, px(1.2f));
            const float my = (a.y + b.y) * 0.5f;
            if (op.kind == Op::Kind::Oracle && n > 1)
            {
                textAt(dl, fonts.strong, 12.5f, ImVec2(cx, my - px(8)), theme::u32(theme::Text), "Oracle");
                textAt(dl, fonts.mono, 11.0f, ImVec2(cx, my + px(9)), theme::u32(theme::TextDim), ket(op.basis).c_str());
            }
            else
                textAt(dl, fonts.strong, 12.5f, ImVec2(cx, my), theme::u32(theme::Text), op.kind == Op::Kind::Oracle ? "Orc" : "Diffuse");
            break;
        }
        case Op::Kind::Measure:
        {
            const ImVec2 mc(cx, wireY(op.target));
            const ImVec2 a(mc.x - box.x * 0.5f, mc.y - box.y * 0.5f), b(mc.x + box.x * 0.5f, mc.y + box.y * 0.5f);
            dl->AddRectFilled(a, b, theme::u32(theme::Raised), px(4));
            dl->AddRect(a, b, theme::u32(fam, 0.9f), px(4), 0, px(1.2f));
            // meter: arc and needle
            const ImVec2 pivot(mc.x, mc.y + px(6));
            dl->PathArcTo(pivot, px(9), std::numbers::pi_v<float>, 2 * std::numbers::pi_v<float>, 16);
            dl->PathStroke(theme::u32(theme::Text), 0, px(1.4f));
            dl->AddLine(pivot, ImVec2(pivot.x + px(6), pivot.y - px(9)), theme::u32(theme::Text), px(1.4f));
            textAt(dl, fonts.mono, 11.0f, ImVec2(b.x + px(7), a.y + px(2)), theme::u32(theme::Accent), op.outcome ? "1" : "0");
            break;
        }
        }
    }

    // wire labels stay pinned while the circuit scrolls under them
    const float pinX = ImGui::GetWindowPos().x;
    dl->AddRectFilled(ImVec2(pinX, o.y), ImVec2(pinX + labelW - px(16), o.y + contentH), theme::u32(theme::Panel));
    for (int q = 0; q < n; ++q)
    {
        char label[8];
        std::snprintf(label, sizeof(label), "q%d", q);
        const float lp = 13.0f * scale;
        const ImVec2 ts = fonts.mono->CalcTextSizeA(lp, FLT_MAX, 0, label);
        dl->AddText(fonts.mono, lp, ImVec2(pinX + px(6), std::floor(wireY(q) - ts.y * 0.5f)),
            theme::u32(q == target ? theme::Accent : theme::TextDim), label);
    }
    ImGui::EndChild();
    ImGui::End();
}

// ---------------------------------------------------------------- centre: particle canvas

void App::canvas(const Rect& r, float dt)
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->PushClipRect(r.min, r.max, false);
    dl->AddRectFilled(r.min, r.max, theme::u32(theme::Canvas));

    const ImVec2 sz = r.size();
    const ImVec2 c(r.min.x + sz.x * 0.5f, r.min.y + sz.y * 0.5f);
    const float R = std::max(px(40), std::min(sz.x, sz.y) * 0.5f - px(78));
    const size_t d = probs.size();

    dl->AddCircle(c, R, theme::u32(theme::Border, 0.8f), 0, px(1));
    for (size_t i = 0; i < d; ++i)
        dl->AddCircleFilled(ParticleSystem::slot(i, d, c, R), px(1.8f), theme::u32(theme::Border));

    particles.update(dt, probs, colors, c, R, scale);
    particles.draw(dl, scale);

    // basis labels: all of them when they fit, otherwise only the likely ones
    const bool all = d <= 16;
    for (size_t i = 0; i < d; ++i)
    {
        if (!all && probs[i] < 0.02)
            continue;
        const ImVec2 lp = ParticleSystem::slot(i, d, c, R + px(38) + ParticleSystem::spread(d, R, scale));
        const bool zero = probs[i] < 5e-5;
        textAt(dl, fonts.mono, 12.5f, ImVec2(lp.x, lp.y - px(7)), theme::u32(zero ? theme::TextFaint : theme::Text), ket(i).c_str());
        if (!zero)
            textAt(dl, fonts.mono, 11.0f, ImVec2(lp.x, lp.y + px(9)), theme::u32(theme::TextDim), format("%.1f%%", probs[i] * 100).c_str());
    }

    // centre readout; a tie has no single most likely outcome, so say so
    const double top = probs[mostLikely];
    const auto tied = std::count_if(probs.begin(), probs.end(), [&](double p) { return std::abs(p - top) < 1e-6; });
    if (tied == 1)
    {
        textAt(dl, fonts.strong, 11.0f, ImVec2(c.x, c.y - px(28)), theme::u32(theme::TextFaint), "MOST LIKELY");
        textAt(dl, fonts.mono, 24.0f, ImVec2(c.x, c.y), theme::u32(theme::Text), ket(mostLikely).c_str());
        textAt(dl, fonts.mono, 13.0f, ImVec2(c.x, c.y + px(26)), theme::u32(theme::TextDim), format("%.1f%%", top * 100).c_str());
    }
    else
    {
        textAt(dl, fonts.strong, 11.0f, ImVec2(c.x, c.y - px(28)), theme::u32(theme::TextFaint), "EQUALLY LIKELY");
        textAt(dl, fonts.mono, 24.0f, ImVec2(c.x, c.y), theme::u32(theme::Text), format("%.0f outcomes", double(tied)).c_str());
        textAt(dl, fonts.mono, 13.0f, ImVec2(c.x, c.y + px(26)), theme::u32(theme::TextDim), format("%.1f%% each", top * 100).c_str());
    }

    // phase wheel legend, bottom left
    const ImVec2 wc(r.min.x + px(46), r.max.y - px(44));
    const float wr = px(17);
    const int segs = 48;
    for (int k = 0; k < segs; ++k)
    {
        const float a0 = 2 * std::numbers::pi_v<float> * float(k) / segs;
        const float a1 = 2 * std::numbers::pi_v<float> * float(k + 1) / segs;
        dl->PathArcTo(wc, wr, -a0, -a1 - 0.01f, 3);
        dl->PathStroke(theme::u32(phaseColor((a0 + a1) * 0.5, 1.0)), 0, px(6));
    }
    textAt(dl, fonts.mono, 10.5f, ImVec2(wc.x + wr + px(12), wc.y), theme::u32(theme::TextDim), "0");
    textAt(dl, fonts.mono, 10.5f, ImVec2(wc.x - wr - px(12), wc.y), theme::u32(theme::TextDim), kPi);
    textAt(dl, fonts.strong, 10.5f, ImVec2(wc.x, wc.y - wr - px(14)), theme::u32(theme::TextFaint), "PHASE");

    // reading guide, bottom right
    const char* guide[] = { "Density follows probability", "Hue is phase relative to the most likely state", "Gray means the phase was lost to noise" };
    float gy = r.max.y - px(20);
    for (int k = 2; k >= 0; --k)
    {
        const float gp = 12.0f * scale;
        const ImVec2 ts = fonts.ui->CalcTextSizeA(gp, FLT_MAX, 0, guide[k]);
        dl->AddText(fonts.ui, gp, ImVec2(r.max.x - px(18) - ts.x, gy - ts.y), theme::u32(theme::TextFaint), guide[k]);
        gy -= ts.y + px(2);
    }

    // toast, top centre
    if (toastTime > 0 && !toast.empty())
    {
        const float alpha = std::min(1.0f, toastTime / 0.4f);
        const float tp = 13.5f * scale;
        const ImVec2 ts = fonts.strong->CalcTextSizeA(tp, FLT_MAX, 0, toast.c_str());
        const ImVec2 a(c.x - ts.x * 0.5f - px(16), r.min.y + px(18)), b(c.x + ts.x * 0.5f + px(16), r.min.y + px(18) + ts.y + px(14));
        dl->AddRectFilled(a, b, theme::u32(theme::Raised, alpha), px(8));
        dl->AddRect(a, b, theme::u32(theme::Border, alpha), px(8));
        dl->AddText(fonts.strong, tp, ImVec2(a.x + px(16), a.y + px(7)), theme::u32(theme::Text, alpha), toast.c_str());
    }
    dl->PopClipRect();
}

// ---------------------------------------------------------------- help

void App::helpWindow()
{
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(580), std::min(px(640), vp->WorkSize.y - px(80))), ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(8));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(22), px(18)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::Raised);
    const bool open = ImGui::Begin("What am I looking at?", &showHelp, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!open)
    {
        ImGui::End();
        return;
    }

    auto heading = [&](const char* text)
    {
        ImGui::Dummy(ImVec2(0, px(6)));
        ImGui::PushFont(fonts.strong, 15.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopFont();
    };
    auto para = [&](const char* text)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::rgb(196, 202, 214));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    };

    para("Each cluster of particles around the ring is one possible outcome for the qubit register, "
         "labeled |000⟩, |001⟩ and so on.");
    para("How many particles show up in a cluster is proportional to that outcome's probability. "
         "Color is the outcome's phase, an extra piece of quantum information beyond plain probability. "
         "Phase only means something relative to another state, so colors are measured against the most "
         "likely outcome. When noise destroys that relationship the color fades to gray.");

    heading("Superposition: press H");
    para("A classical bit is 0 or 1. A qubit in superposition is a mix of both until it's measured. "
         "Here that shows up as probability spreading across more than one cluster instead of sitting in just one.");

    heading("Entanglement: press Bell pair, or H then CNOT");
    para("Two qubits become linked so that measuring one determines the other, even though neither had a fixed "
         "value on its own. Probability concentrates on the outcomes where those two qubits agree, and both of "
         "their Bloch vectors shrink to the center: neither qubit has a state of its own any more.");

    heading("Measurement: press Measure");
    para("Right now the register can hold many possible outcomes at once. Measuring forces it to land on exactly "
         "one, and every particle snaps into a single cluster. That's the collapse: it isn't decided until you look. "
         "Measuring one qubit of a Bell pair collapses the other one too.");

    heading("Grover's search: press Run search");
    para("A real quantum search algorithm. Instead of checking answers one at a time, it amplifies the probability "
         "of the correct one with every pass, so after a few rounds that outcome dominates. Use Step to watch one "
         "round at a time, then Measure to collapse to the answer.");

    heading("Quantum Fourier transform: press QFT");
    para("Turns a basis state into an equal superposition whose phases wind around the circle. Apply X to the "
         "last qubit first and the colors step through the phase wheel in order.");

    heading("Noise");
    para("Gate error adds a depolarizing error after every gate. Relaxation (T1) pulls each qubit back toward |0⟩ "
         "over time. Dephasing (T2) erases phase information, so colors drain to gray and the Bloch vectors "
         "shrink toward the vertical axis. Fidelity compares the result with a noiseless run of the same circuit.");

    heading("Keyboard");
    if (ImGui::BeginTable("keys", 2, ImGuiTableFlags_SizingFixedFit))
    {
        const char* keys[][2] = {
            { "H  X  Y  Z  S  T", "Apply that gate to the target qubit" },
            { "1 - 8", "Choose the target qubit" },
            { "M", "Measure the target qubit" },
            { "R", "Reset the register" },
            { "F1", "Show or hide this window" },
        };
        for (const auto& row : keys)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::PushFont(fonts.mono, 13.5f);
            ImGui::TextColored(theme::Accent, "%s", row[0]);
            ImGui::PopFont();
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(row[1]);
        }
        ImGui::EndTable();
    }
    ImGui::End();
}
