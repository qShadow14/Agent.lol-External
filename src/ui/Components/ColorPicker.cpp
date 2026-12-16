#include "ComponentsInternal.hpp"

#include <algorithm>
#include <cstdio>

namespace UI
{
    bool ColorPicker(const char* label, float color[4], const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);
        const Theme::Palette& p = Internal::Pal();
        float height = Internal::RowH(30.0f);

        ImRect rect = Internal::BeginRow(id, height);
        bool hovered = enabled && ImGui::IsItemHovered();
        float hov = Anim::GetBoolProgress(id ^ 0x51AB, hovered, 14.0f);
        Internal::DrawHoverWash(rect, hov);

        // Swatch on the right.
        const float swW = 40.0f, swH = 20.0f;
        ImRect swatch(ImVec2(rect.Max.x - swW - 2.0f, rect.Min.y + (height - swH) * 0.5f),
                      ImVec2(rect.Max.x - 2.0f, rect.Min.y + (height + swH) * 0.5f));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 col = ImGui::ColorConvertFloat4ToU32({ color[0], color[1], color[2], color[3] });
        if (!enabled)
            col = Internal::WithAlpha(col, 0.55f);
        dl->AddRectFilled(swatch.Min, swatch.Max, col, 5.0f);
        dl->AddRect(swatch.Min, swatch.Max,
                    Internal::LerpU32(p.border, 0xFFFFFF, hov * 0.35f), 5.0f);
        // Split sheen for depth on light swatches.
        dl->AddRectFilled(swatch.Min, ImVec2(swatch.Max.x, swatch.Min.y + swH * 0.5f),
                          Internal::WithAlpha(0xFFFFFF, 0.06f), 5.0f);

        ImRect labelRect(rect.Min, ImVec2(swatch.Min.x - 8.0f, rect.Max.y));
        Internal::DrawLabel(label, labelRect, enabled);

        // Exact value readout, right-aligned before the swatch.
        {
            auto to255 = [](float v) { return (int)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            char hex[16];
            if (color[3] < 0.999f)
                std::snprintf(hex, sizeof(hex), "#%02X%02X%02X%02X",
                              to255(color[0]), to255(color[1]), to255(color[2]), to255(color[3]));
            else
                std::snprintf(hex, sizeof(hex), "#%02X%02X%02X",
                              to255(color[0]), to255(color[1]), to255(color[2]));
            ImFont* small = Theme::FontSmall ? Theme::FontSmall : ImGui::GetFont();
            float tw = small->CalcTextSizeA(small->FontSize, 1000.0f, 0.0f, hex).x;
            dl->AddText(small, small->FontSize,
                        ImVec2(swatch.Min.x - 8.0f - tw, rect.Min.y + (height - small->FontSize) * 0.5f),
                        enabled ? p.textSecondary : p.textDisabled, hex);
        }

        bool changed = false;
        if (enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            if (ImGui::IsPopupOpen((id ^ 0xC0101), ImGuiPopupFlags_None))
                ImGui::CloseCurrentPopup();
            else
            {
                ImGui::SetNextWindowPos(ImVec2(swatch.Min.x - 196.0f, swatch.Max.y + 4.0f));
                ImGui::OpenPopupEx((id ^ 0xC0101));
            }
        }

        if (enabled && ImGui::BeginPopupEx((id ^ 0xC0101),
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
        {
            float before[4] = { color[0], color[1], color[2], color[3] };
            ImGui::SetNextItemWidth(218.0f);
            ImGui::ColorPicker4("##picker", color,
                                ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoLabel |
                                ImGuiColorEditFlags_AlphaBar);
            if (color[0] != before[0] || color[1] != before[1] ||
                color[2] != before[2] || color[3] != before[3])
                changed = true;

            // Monochrome preset swatches (keeps the B/W identity obvious).
            static const float presets[][4] = {
                { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.65f, 0.65f, 0.65f, 1.0f },
                { 0.35f, 0.35f, 0.35f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f },
            };
            ImGui::Spacing();
            for (int i = 0; i < 4; ++i)
            {
                ImVec2 sp = ImGui::GetCursorScreenPos();
                ImRect pr(sp, sp + ImVec2(24, 18));
                InvisibleButtonId(ImGui::GetID(5000 + i), pr.GetSize());
                ImU32 pc = ImGui::ColorConvertFloat4ToU32({ presets[i][0], presets[i][1], presets[i][2], 1.0f });
                dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(pr.Min, pr.Max, pc, 4.0f);
                dl->AddRect(pr.Min, pr.Max, p.border, 4.0f);
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                {
                    for (int j = 0; j < 4; ++j)
                        color[j] = presets[i][j];
                    changed = true;
                }
                if (i < 3)
                    ImGui::SameLine();
            }
            ImGui::EndPopup();
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
