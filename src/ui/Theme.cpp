#include "Theme.hpp"

#include <cmath>
#include <string>

namespace UI::Theme
{
    ImFont* FontRegular  = nullptr;
    ImFont* FontSemibold = nullptr;
    ImFont* FontTitle    = nullptr;
    ImFont* FontSmall    = nullptr;
    ImFont* FontLogo     = nullptr;

    float RowScale = 1.0f;

    namespace
    {
        constexpr ImU32 Hex(unsigned int rgb) { return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0xFF); }

        const Palette kMidnight = {
            Hex(0x090909), Hex(0x101010), Hex(0x151515), Hex(0x1A1A1A), Hex(0x222222),
            Hex(0x282828), Hex(0xFFFFFF), Hex(0xA0A0A0), Hex(0x555555)
        };
        const Palette kGraphite = {
            Hex(0x0E0E0E), Hex(0x151515), Hex(0x1B1B1B), Hex(0x212121), Hex(0x292929),
            Hex(0x303030), Hex(0xFFFFFF), Hex(0xA8A8A8), Hex(0x5C5C5C)
        };
        const Palette kOnyx = {
            Hex(0x050505), Hex(0x0A0A0A), Hex(0x101010), Hex(0x141414), Hex(0x1C1C1C),
            Hex(0x232323), Hex(0xFFFFFF), Hex(0x9A9A9A), Hex(0x4A4A4A)
        };

        const Palette* kPalettes[ThemeCount] = { &kMidnight, &kGraphite, &kOnyx };
        int g_variant = ThemeMidnight;
    }

    const Palette& GetPalette() { return *kPalettes[g_variant]; }
    int  GetThemeVariant() { return g_variant; }
    void SetThemeVariant(int variant)
    {
        if (variant >= 0 && variant < ThemeCount)
            g_variant = variant;
    }

    void ApplyTheme()
    {
        const Palette& c = GetPalette();
        ImGuiStyle& s = ImGui::GetStyle();

        s.WindowRounding    = 0.0f; // outer frame is drawn manually with a region
        s.ChildRounding     = kPanelRounding;
        s.PopupRounding     = kPanelRounding;
        s.FrameRounding     = kControlRounding;
        s.GrabRounding      = 6.0f;
        s.ScrollbarRounding = 6.0f;
        s.TabRounding       = kControlRounding;

        s.WindowPadding     = ImVec2(0, 0);
        s.FramePadding      = ImVec2(8, 4);
        s.ItemSpacing       = ImVec2(8, 6);
        s.ItemInnerSpacing  = ImVec2(6, 4);
        s.ScrollbarSize     = 10.0f;
        s.GrabMinSize       = 10.0f;
        s.WindowBorderSize  = 1.0f;
        s.ChildBorderSize   = 1.0f;
        s.PopupBorderSize   = 1.0f;
        s.FrameBorderSize   = 1.0f;

        auto col = [&](ImU32 u) { return ImGui::ColorConvertU32ToFloat4(u); };

        s.Colors[ImGuiCol_WindowBg]          = col(c.windowBg);
        s.Colors[ImGuiCol_ChildBg]           = col(c.windowBg);
        s.Colors[ImGuiCol_PopupBg]           = col(c.elevatedBg);
        s.Colors[ImGuiCol_Border]            = col(c.border);
        // Monochrome title bars / menus / tabs (never leave ImGui defaults).
        s.Colors[ImGuiCol_TitleBg]           = col(c.panelBg);
        s.Colors[ImGuiCol_TitleBgActive]     = col(c.panelBg);
        s.Colors[ImGuiCol_TitleBgCollapsed]  = col(c.sidebarBg);
        s.Colors[ImGuiCol_MenuBarBg]         = col(c.panelBg);
        s.Colors[ImGuiCol_Tab]               = col(c.panelBg);
        s.Colors[ImGuiCol_TabHovered]        = col(c.hoverBg);
        s.Colors[ImGuiCol_TabSelected]       = col(c.elevatedBg);
        s.Colors[ImGuiCol_TabDimmed]         = col(c.panelBg);
        s.Colors[ImGuiCol_TabDimmedSelected] = col(c.elevatedBg);
        s.Colors[ImGuiCol_ResizeGrip]        = ImVec4(1, 1, 1, 0.04f);
        s.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(1, 1, 1, 0.12f);
        s.Colors[ImGuiCol_ResizeGripActive]  = ImVec4(1, 1, 1, 0.20f);
        s.Colors[ImGuiCol_NavCursor]         = col(c.text);
        s.Colors[ImGuiCol_ModalWindowDimBg]  = ImVec4(0, 0, 0, 0.55f);
        s.Colors[ImGuiCol_FrameBg]           = col(c.elevatedBg);
        s.Colors[ImGuiCol_FrameBgHovered]    = col(c.hoverBg);
        s.Colors[ImGuiCol_FrameBgActive]     = col(c.hoverBg);
        s.Colors[ImGuiCol_Text]              = col(c.text);
        s.Colors[ImGuiCol_TextDisabled]      = col(c.textSecondary);
        s.Colors[ImGuiCol_Button]            = col(c.elevatedBg);
        s.Colors[ImGuiCol_ButtonHovered]     = col(c.hoverBg);
        s.Colors[ImGuiCol_ButtonActive]      = ImGui::ColorConvertU32ToFloat4(Hex(0x2C2C2C));
        s.Colors[ImGuiCol_Header]            = col(c.elevatedBg);
        s.Colors[ImGuiCol_HeaderHovered]     = col(c.hoverBg);
        s.Colors[ImGuiCol_HeaderActive]      = col(c.hoverBg);
        s.Colors[ImGuiCol_ScrollbarBg]       = ImVec4(0, 0, 0, 0);
        s.Colors[ImGuiCol_ScrollbarGrab]     = ImGui::ColorConvertU32ToFloat4(Hex(0x2B2B2B));
        s.Colors[ImGuiCol_ScrollbarGrabHovered] = ImGui::ColorConvertU32ToFloat4(Hex(0x3D3D3D));
        s.Colors[ImGuiCol_ScrollbarGrabActive]  = ImGui::ColorConvertU32ToFloat4(Hex(0x4A4A4A));
        s.Colors[ImGuiCol_Separator]         = col(c.border);
        s.Colors[ImGuiCol_SeparatorHovered]  = col(c.border);
        s.Colors[ImGuiCol_CheckMark]         = col(c.text);
        s.Colors[ImGuiCol_SliderGrab]        = col(c.text);
        s.Colors[ImGuiCol_SliderGrabActive]  = col(c.text);
        s.Colors[ImGuiCol_TextSelectedBg]    = ImVec4(1, 1, 1, 0.22f);
        s.Colors[ImGuiCol_DragDropTarget]    = ImVec4(1, 1, 1, 0.35f);
    }

    void LoadFonts(float dpiScale)
    {
        if (dpiScale < 0.85f) dpiScale = 0.85f;
        if (dpiScale > 1.35f) dpiScale = 1.35f;

        ImGuiIO& io = ImGui::GetIO();
        const char* fontsDir = "C:\\Windows\\Fonts\\";

        auto tryLoad = [&](const char* file, float size) -> ImFont* {
            return io.Fonts->AddFontFromFileTTF((std::string(fontsDir) + file).c_str(), size);
        };

        FontRegular  = tryLoad("segoeui.ttf", 15.5f * dpiScale);
        FontSemibold = tryLoad("segoeuib.ttf", 15.0f * dpiScale);
        FontTitle    = tryLoad("segoeuib.ttf", 21.0f * dpiScale);
        FontSmall    = tryLoad("segoeui.ttf", 13.5f * dpiScale);
        FontLogo     = tryLoad("segoeuib.ttf", 17.0f * dpiScale);

        if (!FontRegular)  FontRegular  = io.Fonts->AddFontDefault();
        if (!FontSemibold) FontSemibold = FontRegular;
        if (!FontTitle)    FontTitle    = FontSemibold;
        if (!FontSmall)    FontSmall    = FontRegular;
        if (!FontLogo)     FontLogo     = FontSemibold;

        io.FontDefault = FontRegular;
    }
}
