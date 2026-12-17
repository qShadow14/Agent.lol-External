#include "ComponentsInternal.hpp"

namespace UI
{
    namespace
    {
        // Small inline keybind chip drawn between a row's label and its switch.
        // Returns true when the bound key changed (bound, cleared or rebound).
        bool KeybindChip(ImGuiID id, int* key, const ImRect& chip, bool rowHovered, bool enabled)
        {
            const Theme::Palette& p = Internal::Pal();
            bool hovered = enabled && rowHovered &&
                           ImGui::IsMouseHoveringRect(chip.Min, chip.Max);
            float hov = Anim::GetBoolProgress(id ^ 0x7A3F, hovered, 16.0f);
            bool capturing = Internal::IsCapturingKeybind(id);
            bool changed = false;

            if (enabled && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                Internal::BeginKeybindCapture(id);
            else if (enabled && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            {
                if (*key != 0)
                {
                    *key = 0;
                    changed = true;
                }
                Internal::CancelKeybindCapture();
            }

            if (capturing && enabled)
            {
                if (Internal::PollKeybindCapture(id, key))
                    changed = true;
            }
            else if (capturing)
            {
                Internal::CancelKeybindCapture();
            }
            capturing = Internal::IsCapturingKeybind(id);

            ImDrawList* dl = ImGui::GetWindowDrawList();
            float pulse = capturing ? (0.55f + 0.45f * std::sin(ImGui::GetTime() * 6.0f)) : 0.0f;
            ImU32 bg = Internal::LerpU32(p.elevatedBg, p.hoverBg, std::max(hov, pulse * 0.5f));
            if (!enabled)
                bg = Internal::WithAlpha(bg, 0.55f);
            dl->AddRectFilled(chip.Min, chip.Max, bg, 5.0f);
            ImU32 border = capturing ? Internal::WithAlpha(0xFFFFFF, 0.35f + pulse * 0.65f)
                                     : Internal::WithAlpha(p.border, enabled ? 1.0f : 0.5f);
            dl->AddRect(chip.Min, chip.Max, border, 5.0f);

            std::string text = capturing ? "..." : Internal::CompactKeyName(*key);
            if (!text.empty())
            {
                ImVec2 ts = ImGui::CalcTextSize(text.c_str());
                dl->AddText(ImVec2(chip.Min.x + (chip.GetWidth() - ts.x) * 0.5f,
                                  chip.Min.y + (chip.GetHeight() - ts.y) * 0.5f),
                            enabled ? (capturing ? p.text : p.textSecondary) : p.textDisabled,
                            text.c_str());
            }
            return changed;
        }
    }

    bool Toggle(const char* label, bool* value, const char* desc, bool enabled)
    {
        return Toggle(label, value, nullptr, desc, enabled);
    }

    bool Toggle(const char* label, bool* value, int* key, const char* desc, bool enabled)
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

        // Optional keybind chip, left of the switch.
        const ImGuiID chipId = id ^ 0x4B1D;
        bool wasCapturing = key && Internal::IsCapturingKeybind(chipId);
        ImRect chipRect;
        bool chipHovered = false;
        bool changed = false;
        if (key)
        {
            std::string preview = Internal::IsCapturingKeybind(chipId)
                                      ? "..."
                                      : Internal::CompactKeyName(*key);
            float textW = preview.empty() ? 0.0f : ImGui::CalcTextSize(preview.c_str()).x;
            float chipW = std::clamp(textW + 12.0f, 26.0f, 50.0f);
            chipRect = ImRect(
                ImVec2(trackRect.Min.x - 8.0f - chipW, rect.Min.y + (height - sh) * 0.5f),
                ImVec2(trackRect.Min.x - 8.0f, rect.Min.y + (height + sh) * 0.5f));
            chipHovered = hovered && ImGui::IsMouseHoveringRect(chipRect.Min, chipRect.Max);
            if (KeybindChip(chipId, key, chipRect, hovered, enabled))
                changed = true;
        }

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

        // Label (leave room for the chip and switch).
        float labelRight = (key ? chipRect.Min.x : trackRect.Min.x) - 8.0f;
        ImRect labelRect(rect.Min, ImVec2(labelRight, rect.Max.y));
        Internal::DrawLabel(label, labelRect, enabled);

        if (enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            if (wasCapturing)
            {
                // The click either bound a key or cancels the capture; never
                // flip the setting from a binding click.
                Internal::CancelKeybindCapture();
            }
            else if (!(key && chipHovered))
            {
                *value = !*value;
                changed = true;
            }
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
