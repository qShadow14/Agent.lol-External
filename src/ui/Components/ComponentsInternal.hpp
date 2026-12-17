#pragma once

// Shared helpers for the component implementations. Not part of the public API.

#include "../Components.hpp"
#include "imgui_internal.h"
#include "../Animation.hpp"
#include "../Theme.hpp"
#include <algorithm>
#include <cmath>

namespace UI::Internal
{
    inline const Theme::Palette& Pal() { return Theme::GetPalette(); }
    inline float RowH(float base) { return base * Theme::RowScale; }

    // Component code uses bare 0xRRGGBB literals; ImGui U32 colors carry the
    // alpha byte in bits 24-31. Treat a zero alpha byte as opaque.
    inline ImU32 FixAlpha(ImU32 col) { return (col >> 24) == 0 ? (col | 0xFF000000u) : col; }

    inline ImU32 WithAlpha(ImU32 col, float alpha)
    {
        ImVec4 c = ImGui::ColorConvertU32ToFloat4(FixAlpha(col));
        c.w *= std::clamp(alpha, 0.0f, 1.0f);
        return ImGui::ColorConvertFloat4ToU32(c);
    }

    inline ImU32 LerpU32(ImU32 a, ImU32 b, float t)
    {
        a = FixAlpha(a);
        b = FixAlpha(b);
        ImVec4 ca = ImGui::ColorConvertU32ToFloat4(a);
        ImVec4 cb = ImGui::ColorConvertU32ToFloat4(b);
        t = std::clamp(t, 0.0f, 1.0f);
        return ImGui::ColorConvertFloat4ToU32({ ca.x + (cb.x - ca.x) * t,
                                                  ca.y + (cb.y - ca.y) * t,
                                                  ca.z + (cb.z - ca.z) * t,
                                                  ca.w + (cb.w - ca.w) * t });
    }

    // Standard setting-row label: white text (dimmed when disabled), vertically
    // centered in `rect`. Text is clipped to the rect width.
    inline void DrawLabel(const char* label, const ImRect& rect, bool enabled)
    {
        if (!label || !*label)
            return;
        const Theme::Palette& p = Pal();
        ImVec2 textSize = ImGui::CalcTextSize(label);
        float y = rect.Min.y + (rect.GetHeight() - textSize.y) * 0.5f;
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(rect.Min.x, y), enabled ? p.text : p.textDisabled, label);
        (void)0;
    }

    // Reserve a full-width row of `height`, return its screen rect.
    // The invisible button in the row gives hover/disable handling for free.
    inline ImRect BeginRow(ImGuiID id, float height)
    {
        ImVec2 avail = ImGui::GetContentRegionAvail();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImRect rect(pos, pos + ImVec2(avail.x, height));
        InvisibleButtonId(id ^ 0x9E3779B9, rect.GetSize());
        return rect;
    }

    // Animated hover wash behind a row (drawn right after BeginRow so the
    // control paints on top).
    inline float UpdateHover(ImGuiID id, float height)
    {
        (void)height;
        float hov = Anim::GetBoolProgress(id ^ 0x51AB, ImGui::IsItemHovered(), 14.0f);
        return hov;
    }

    inline void DrawHoverWash(const ImRect& rect, float hov)
    {
        if (hov <= 0.01f)
            return;
        ImGui::GetWindowDrawList()->AddRectFilled(
            rect.Min, rect.Max, WithAlpha(0xFFFFFF, hov * 0.045f), 6.0f);
    }

    std::string KeyName(int key);
    // Short key name for the inline chip ("Mouse 1" -> "M1", "Left Ctrl" -> "Ctrl").
    std::string CompactKeyName(int key);

    // --- Keybind capture ----------------------------------------------------
    // Shared by the Keybind row and the inline chip on Toggle rows. Only one
    // binding is captured at a time; it is keyed by the widget's ImGuiID.
    bool IsCapturingKeybind(ImGuiID id);
    bool IsAnyKeybindCapturing();          // any row/chip currently capturing
    void BeginKeybindCapture(ImGuiID id);   // toggles capture on/off for id
    void CancelKeybindCapture();
    // Polls the active capture. Returns true when *key changed this frame.
    bool PollKeybindCapture(ImGuiID id, int* key);
}
