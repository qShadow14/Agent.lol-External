#include "ComponentsInternal.hpp"
#include <cstdio>
#include <cmath>

namespace UI
{
    namespace
    {
        bool SliderImpl(const char* label, float* value, float minValue, float maxValue,
                        const char* format, const char* desc, bool enabled, bool integerDisplay = false)
        {
            ImGuiID id = ImGui::GetID(label);
            const Theme::Palette& p = Internal::Pal();
            float availW = ImGui::GetContentRegionAvail().x;

            // Label line (label left, value right).
            ImVec2 labelPos = ImGui::GetCursorScreenPos();
            float labelH = Internal::RowH(20.0f);
            ImDrawList* dl = ImGui::GetWindowDrawList();

            char valueBuf[64];
            if (integerDisplay)
                std::snprintf(valueBuf, sizeof(valueBuf), format, (int)std::lround(*value));
            else
                std::snprintf(valueBuf, sizeof(valueBuf), format, *value);
            ImVec2 valSize = ImGui::CalcTextSize(valueBuf);

            float textY = labelPos.y + (labelH - ImGui::GetTextLineHeight()) * 0.5f;
            dl->AddText(ImVec2(labelPos.x, textY), enabled ? p.text : p.textDisabled, label);
            ImGui::PushFont(Theme::FontSemibold ? Theme::FontSemibold : ImGui::GetFont());
            dl->AddText(ImVec2(labelPos.x + availW - valSize.x, textY),
                        enabled ? p.textSecondary : p.textDisabled, valueBuf);
            ImGui::PopFont();

            ImGui::Dummy(ImVec2(availW, labelH));
            bool hoveredLabel = ImGui::IsItemHovered();

            // Track.
            float trackH = 18.0f * Theme::RowScale + 4.0f;
            ImVec2 trackPos = ImGui::GetCursorScreenPos();
            ImRect trackRect(trackPos, trackPos + ImVec2(availW, trackH));

            float t = (maxValue > minValue) ? (*value - minValue) / (maxValue - minValue) : 0.0f;
            t = std::clamp(t, 0.0f, 1.0f);
            float animT = Anim::GetFloat(id ^ 0x31F7, t, 22.0f, t);

            float barY = trackRect.Min.y + trackH * 0.5f;
            float barH = 5.0f;
            ImRect bar(trackRect.Min.x, barY - barH * 0.5f, trackRect.Max.x, barY + barH * 0.5f);
            dl->AddRectFilled(bar.Min, bar.Max,
                              Internal::WithAlpha(0x262626, enabled ? 1.0f : 0.55f), barH * 0.5f);
            float fillW = bar.GetWidth() * animT;
            if (fillW > 1.0f)
                dl->AddRectFilled(bar.Min, ImVec2(bar.Min.x + fillW, bar.Max.y),
                                  Internal::WithAlpha(0xFFFFFF, enabled ? 1.0f : 0.55f), barH * 0.5f);

            bool hovered = ImGui::IsItemHovered();
            InvisibleButtonId(ImGui::GetID((id ^ 0x77C1)), trackRect.GetSize());
            hovered = hovered || ImGui::IsItemHovered();

            float knobGrow = Anim::GetBoolProgress(id ^ 0x2BEE, hovered || ImGui::IsItemActive(), 16.0f);
            float knobR = 5.5f + knobGrow * 1.5f;
            ImVec2 knobC(bar.Min.x + fillW, barY);
            dl->AddCircleFilled(knobC, knobR, Internal::WithAlpha(0xFFFFFF, enabled ? 1.0f : 0.55f), 20);
            dl->AddCircle(knobC, knobR, Internal::WithAlpha(0x090909, 0.35f), 20, 1.2f);

            bool changed = false;
            if (enabled && ImGui::IsItemActive())
            {
                float nt = (ImGui::GetIO().MousePos.x - bar.Min.x) / bar.GetWidth();
                nt = std::clamp(nt, 0.0f, 1.0f);
                float newVal = minValue + nt * (maxValue - minValue);
                if (newVal != *value)
                {
                    *value = newVal;
                    changed = true;
                }
            }
            // Keyboard nudge when hovered.
            if (enabled && hovered)
            {
                float step = (maxValue - minValue) * 0.01f;
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))  { *value = std::max(minValue, *value - step); changed = true; }
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) { *value = std::min(maxValue, *value + step); changed = true; }
            }

            if (desc && *desc)
                Tooltip(desc);
            (void)hoveredLabel;
            return changed;
        }
    }

    bool Slider(const char* label, float* value, float minValue, float maxValue,
                const char* format, const char* desc, bool enabled)
    {
        return SliderImpl(label, value, minValue, maxValue, format ? format : "%.0f", desc, enabled);
    }

    bool SliderInt(const char* label, int* value, int minValue, int maxValue,
                   const char* format, const char* desc, bool enabled)
    {
        float tmp = (float)*value;
        bool changed = SliderImpl(label, &tmp, (float)minValue, (float)maxValue,
                                  format ? format : "%d", desc, enabled, true);
        int iv = (int)std::lround(tmp);
        if (iv != *value)
        {
            *value = iv;
            changed = true;
        }
        return changed;
    }
}
