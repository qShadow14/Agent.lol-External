#pragma once

#include "imgui.h"

// Centralized black-and-white design system for agent.lol.
// All colors, metrics and fonts live here so every component stays consistent.
namespace UI::Theme
{
    // Palette (spec): strict monochrome.
    struct Palette
    {
        ImU32 windowBg;       // #090909 main background
        ImU32 sidebarBg;      // #101010 secondary background
        ImU32 panelBg;        // #151515 panel background
        ImU32 elevatedBg;     // #1A1A1A elevated surfaces
        ImU32 hoverBg;        // #222222 hover background
        ImU32 border;         // #282828 borders
        ImU32 text;           // #FFFFFF primary text
        ImU32 textSecondary;  // #A0A0A0 secondary text
        ImU32 textDisabled;   // #555555 disabled text
    };

    // Three monochrome variants selectable in Settings. All stay black & white.
    enum ThemeVariant : int
    {
        ThemeMidnight = 0, // spec palette
        ThemeGraphite = 1, // slightly lifted greys
        ThemeOnyx     = 2, // near-black, higher contrast
        ThemeCount
    };

    const Palette& GetPalette();
    void SetThemeVariant(int variant);
    int  GetThemeVariant();

    // Applies the palette to ImGuiStyle. Called once at startup and whenever
    // the user picks a different variant in Settings.
    void ApplyTheme();

    // --- Fonts -------------------------------------------------------------
    // Loaded from %WINDIR%\Fonts (Segoe UI family); falls back to ImGui default.
    extern ImFont* FontRegular;   // 13px
    extern ImFont* FontSemibold;  // 13px (labels / nav)
    extern ImFont* FontTitle;     // 18px semibold (page titles)
    extern ImFont* FontSmall;     // 12px regular (descriptions)
    extern ImFont* FontLogo;      // 15px semibold (wordmark)

    void LoadFonts(float dpiScale = 1.0f);

    // --- Metrics -----------------------------------------------------------
    inline constexpr float kWindowRounding   = 10.0f;
    inline constexpr float kPanelRounding    = 8.0f;
    inline constexpr float kControlRounding  = 6.0f;

    // Compact Mode scales row heights (set every frame from AppConfig).
    extern float RowScale; // 1.0 normal, 0.88 compact
}
