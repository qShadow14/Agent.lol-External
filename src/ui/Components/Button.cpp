#include "ComponentsInternal.hpp"
#include <cstring>

namespace UI
{
    bool Button(const char* label, const ImVec2& size, bool primary)
    {
        ImGuiID id = ImGui::GetID(label);
        const Theme::Palette& p = Internal::Pal();

        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImRect rect(pos, pos + size);
        InvisibleButtonId(id, size);
        bool hovered = ImGui::IsItemHovered();
        bool active  = ImGui::IsItemActive();

        float hov = Anim::GetBoolProgress(id ^ 0xB07, hovered, 14.0f);
        float press = Anim::GetBoolProgress(id ^ 0xB08, active, 20.0f);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 bg, border, textCol;
        if (primary)
        {
            bg = Internal::LerpU32(0xF2F2F2, 0xFFFFFF, hov);
            bg = Internal::LerpU32(bg, 0xD9D9D9, press * 0.6f);
            border = bg;
            textCol = 0xFF0A0A0A;
        }
        else
        {
            bg = Internal::LerpU32(p.elevatedBg, p.hoverBg, hov);
            bg = Internal::LerpU32(bg, 0x2C2C2C, press * 0.6f);
            border = Internal::LerpU32(p.border, 0x3A3A3A, hov);
            textCol = p.text;
        }
        dl->AddRectFilled(rect.Min, rect.Max, bg, 6.0f);
        if (!primary)
            dl->AddRect(rect.Min, rect.Max, border, 6.0f);

        // Support ImGui "Label##id" convention: display only the part before ##.
        const char* hash = strstr(label, "##");
        int displayLen = hash ? (int)(hash - label) : (int)strlen(label);
        ImVec2 ts = ImGui::CalcTextSize(label, label + displayLen);
        ImGui::PushFont(Theme::FontSemibold ? Theme::FontSemibold : ImGui::GetFont());
        dl->AddText(ImVec2(rect.Min.x + (size.x - ts.x) * 0.5f,
                           rect.Min.y + (size.y - ts.y) * 0.5f + press * 0.5f),
                    textCol, label, label + displayLen);
        ImGui::PopFont();

        return ImGui::IsItemClicked(ImGuiMouseButton_Left);
    }

    bool Button(const char* label, const ImVec2& size, bool primary, const std::function<void()>& onClick)
    {
        bool clicked = Button(label, size, primary);
        if (clicked && onClick)
            onClick();
        return clicked;
    }
}
