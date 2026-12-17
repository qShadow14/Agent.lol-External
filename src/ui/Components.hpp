#pragma once

#include "imgui.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Reusable ImGui component framework.
//
// Pages never touch raw ImGui widgets for settings — they compose these
// primitives. Every component shares the centralized theme, metrics and
// animation engine, supports disabled/description states, and reports value
// changes through its return value so the backend seam can be notified.
//
// Example page code:
//   if (UI::Toggle("Aim Assist", &cfg.aimAssist, "Smoothly tracks the target"))
//       backend.OnSettingChanged("aimAssist", ...);
//   UI::Slider("FOV Radius", &cfg.aimFov, 10.f, 360.f, "%.0f px");
// ---------------------------------------------------------------------------
namespace UI
{
    // InvisibleButton keyed by a numeric ImGuiID (public API only accepts
    // string IDs; this adapts our hashed component IDs).
    inline bool InvisibleButtonId(ImGuiID id, const ImVec2& size)
    {
        std::string s = "#" + std::to_string((unsigned)id);
        return ImGui::InvisibleButton(s.c_str(), size);
    }

    // --- Layout -------------------------------------------------------------
    // BeginTab opens the page content area (two independently scrolling
    // columns). Call NextColumn() halfway through the page, EndTab() last.
    // With twoColumns=false a single full-width column is used.
    bool BeginTab(const char* id, bool twoColumns = true);
    void NextColumn();
    void EndTab();

    // Section = titled panel card. Begin/End pair like ImGui child windows.
    bool BeginSection(const char* title, const char* desc = nullptr);
    void EndSection();

    // --- Controls -------------------------------------------------------------
    bool Toggle(const char* label, bool* value, const char* desc = nullptr, bool enabled = true);
    // Same row with an inline keybind chip (the small key square) between the
    // label and the switch. Click the chip to bind, right-click to clear.
    bool Toggle(const char* label, bool* value, int* key,
                const char* desc = nullptr, bool enabled = true);
    bool Slider(const char* label, float* value, float minValue, float maxValue,
                const char* format = "%.0f", const char* desc = nullptr, bool enabled = true);
    bool SliderInt(const char* label, int* value, int minValue, int maxValue,
                   const char* format = "%d", const char* desc = nullptr, bool enabled = true);
    bool Dropdown(const char* label, int* value, const std::vector<const char*>& options,
                  const char* desc = nullptr, bool enabled = true);
    bool MultiDropdown(const char* label, uint32_t* mask, const std::vector<const char*>& options,
                       const char* desc = nullptr, bool enabled = true);
    bool Keybind(const char* label, int* key, const char* desc = nullptr, bool enabled = true);
    bool ColorPicker(const char* label, float color[4], const char* desc = nullptr, bool enabled = true);

    // Buttons. `primary` = white filled; default = elevated dark.
    bool Button(const char* label, const ImVec2& size, bool primary = false);
    bool Button(const char* label, const ImVec2& size, bool primary, const std::function<void()>& onClick);

    void Separator();

    // Spinning loader (monochrome arc with a fading tail).
    // Spinner() draws at the cursor and reserves the square space.
    void Spinner(float radius = 9.0f, float alpha = 1.0f);
    // DrawAt paints the same spinner at an explicit screen position.
    void DrawSpinner(ImDrawList* dl, ImVec2 center, float radius, float alpha = 1.0f);

    // --- Feedback -------------------------------------------------------------
    // Call directly after any widget (components do this internally when a
    // description is supplied). Honors the tooltipsEnabled preference.
    void Tooltip(const char* text);

    // True while any keybind row or inline chip is capturing a key. The
    // keybind overlay uses this to avoid firing a hotkey from the very press
    // that binds it.
    bool IsCapturingKeybind();

    enum class NotificationType { Info, Success, Warning };
    void PushNotification(const char* title, const char* message, NotificationType type = NotificationType::Info);
    void RenderNotifications();
    extern bool NotificationsEnabled; // synced from AppConfig by Renderer
    extern bool TooltipsEnabled;      // synced from AppConfig by Renderer
}
