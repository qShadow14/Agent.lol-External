#include "ComponentsInternal.hpp"

namespace UI
{
    bool Toggle(const char* label, bool* value, const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);
        float height = Internal::RowH(30.0f);

        ImRect rect = Internal::BeginRow(id, height);
        bool hovered = enabled && ImGui::IsItemHovered();
        float hov = Anim::GetBoolProgress(id ^ 0x51AB, hovered, 14.0f);
        Internal::DrawHoverWash(rect, hov);

        // Switch geometry (right-aligned).
        const float sw = 34.0f, sh = 19.0f;
        ImRect trackRect(
            ImVec2(rect.Max.x - sw - 2.0f, rect.Min.y + (height - sh) * 0.5f),
            ImVec2(rect.Max.x - 2.0f, rect.Min.y + (height + sh) * 0.5f));

        float prog = Anim::GetBoolProgress(id ^ 0x774D, *value, 16.0f);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const Theme::Palette& p = Internal::Pal();

        // Track: dark steel -> white when on, knob inverts for contrast.
        ImU32 track = Internal::LerpU32(Internal::WithAlpha(0x2A2A2A, enabled ? 1.0f : 0.55f),
                                        Internal::WithAlpha(Internal::Pal().text, enabled ? 1.0f : 0.55f), prog);
        dl->AddRectFilled(trackRect.Min, trackRect.Max, track, sh * 0.5f);
        dl->AddRect(trackRect.Min, trackRect.Max,
                    Internal::WithAlpha(p.border, (1.0f - prog) * (enabled ? 1.0f : 0.5f)), sh * 0.5f);

        float knobR = (sh - 7.0f) * 0.5f;
        float knobX = trackRect.Min.x + 3.5f + knobR + prog * (sw - 7.0f - knobR * 2.0f);
        ImVec2 knobC(knobX, trackRect.Min.y + sh * 0.5f);
        ImU32 knob = Internal::LerpU32(0x8A8A8A, 0x111111, prog);
        if (!enabled)
            knob = Internal::WithAlpha(knob, 0.55f);
        dl->AddCircleFilled(knobC, knobR, knob, 16);

        // Label (leave room for the switch).
        ImRect labelRect(rect.Min, ImVec2(trackRect.Min.x - 8.0f, rect.Max.y));
        Internal::DrawLabel(label, labelRect, enabled);

        bool changed = false;
        if (enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            *value = !*value;
            changed = true;
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
