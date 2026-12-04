#include "Theme.h"
#include <filesystem>
#include <initializer_list>

namespace theme
{
static const char* firstExisting(std::initializer_list<const char*> paths)
{
    for (const char* p : paths)
    {
        std::error_code ec;
        if (std::filesystem::exists(p, ec))
            return p;
    }
    return nullptr;
}

// System fonts instead of bundled files: Segoe UI / Cascadia on Windows,
// DejaVu on Linux. Missing glyphs (kets, arrows) fall back to a symbol font.
Fonts loadFonts()
{
    ImGuiIO& io = ImGui::GetIO();
    const char* symbols = firstExisting({
        "C:/Windows/Fonts/seguisym.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
    });

    auto load = [&](std::initializer_list<const char*> paths) -> ImFont*
    {
        const char* path = firstExisting(paths);
        if (!path)
            return nullptr;
        ImFont* font = io.Fonts->AddFontFromFileTTF(path, 15.0f);
        if (font && symbols)
        {
            ImFontConfig merge;
            merge.MergeMode = true;
            io.Fonts->AddFontFromFileTTF(symbols, 15.0f, &merge);
        }
        return font;
    };

    Fonts f;
    f.ui = load({
        "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
    });
    if (!f.ui)
    {
        f.ui = f.strong = f.mono = io.Fonts->AddFontDefault();
        return f;
    }
    f.unicode = true;
    f.strong = load({
        "C:/Windows/Fonts/seguisb.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
    });
    f.mono = load({
        "C:/Windows/Fonts/CascadiaMono.ttf",
        "C:/Windows/Fonts/consola.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
        "/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono.ttf",
    });
    if (!f.strong)
        f.strong = f.ui;
    if (!f.mono)
        f.mono = f.ui;
    return f;
}

void apply(float scale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* c = style.Colors;

    c[ImGuiCol_Text] = Text;
    c[ImGuiCol_TextDisabled] = TextFaint;
    c[ImGuiCol_WindowBg] = Panel;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = Raised;
    c[ImGuiCol_Border] = Border;
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = Frame;
    c[ImGuiCol_FrameBgHovered] = FrameHover;
    c[ImGuiCol_FrameBgActive] = FrameActive;
    c[ImGuiCol_TitleBg] = Raised;
    c[ImGuiCol_TitleBgActive] = Raised;
    c[ImGuiCol_TitleBgCollapsed] = Raised;
    c[ImGuiCol_MenuBarBg] = Panel;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = Border;
    c[ImGuiCol_ScrollbarGrabHovered] = FrameActive;
    c[ImGuiCol_ScrollbarGrabActive] = TextFaint;
    c[ImGuiCol_CheckMark] = Accent;
    c[ImGuiCol_SliderGrab] = Accent;
    c[ImGuiCol_SliderGrabActive] = rgb(140, 178, 255);
    c[ImGuiCol_Button] = Frame;
    c[ImGuiCol_ButtonHovered] = FrameHover;
    c[ImGuiCol_ButtonActive] = FrameActive;
    c[ImGuiCol_Header] = FrameHover;
    c[ImGuiCol_HeaderHovered] = FrameHover;
    c[ImGuiCol_HeaderActive] = FrameActive;
    c[ImGuiCol_Separator] = Border;
    c[ImGuiCol_SeparatorHovered] = Border;
    c[ImGuiCol_SeparatorActive] = Border;
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripActive] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableHeaderBg] = Panel;
    c[ImGuiCol_TableBorderStrong] = Border;
    c[ImGuiCol_TableBorderLight] = rgb(30, 35, 45);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = rgb(255, 255, 255, 0.018f);
    c[ImGuiCol_TextSelectedBg] = rgb(110, 156, 255, 0.30f);
    c[ImGuiCol_NavCursor] = Accent;
    c[ImGuiCol_ModalWindowDimBg] = rgb(0, 0, 0, 0.55f);

    style.WindowPadding = ImVec2(16, 14);
    style.FramePadding = ImVec2(10, 6);
    style.ItemSpacing = ImVec2(8, 8);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.CellPadding = ImVec2(6, 4);
    style.ScrollbarSize = 10;
    style.GrabMinSize = 10;
    style.WindowBorderSize = 1;
    style.ChildBorderSize = 0;
    style.PopupBorderSize = 1;
    style.FrameBorderSize = 0;
    style.WindowRounding = 0;
    style.ChildRounding = 4;
    style.FrameRounding = 4;
    style.PopupRounding = 6;
    style.ScrollbarRounding = 4;
    style.GrabRounding = 3;
    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    style.SeparatorTextBorderSize = 1;

    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}
}
