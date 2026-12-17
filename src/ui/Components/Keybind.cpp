#include "ComponentsInternal.hpp"

#include <cstdio>

namespace UI
{
    namespace Internal
    {
        std::string KeyName(int key)
        {
            if (key == 0)
                return "None";
            if (key >= 1000 && key < 1005)
            {
                static const char* names[] = { "Mouse 1", "Mouse 2", "Mouse 3", "Mouse 4", "Mouse 5" };
                return names[key - 1000];
            }
            const char* name = ImGui::GetKeyName((ImGuiKey)key);
            return name ? name : "None";
        }

        std::string CompactKeyName(int key)
        {
            if (key == 0)
                return "";
            if (key >= 1000 && key < 1005)
            {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "M%d", key - 1000 + 1);
                return buf;
            }
            std::string name = KeyName(key);
            // "Left Ctrl" / "Right Shift" -> "Ctrl" / "Shift".
            if (name.rfind("Left ", 0) == 0 || name.rfind("Right ", 0) == 0)
                name = name.substr(5);
            if (name == "Super")
                name = "Win";
            return name;
        }

        namespace
        {
            ImGuiID g_bindingId = 0;  // currently capturing ID (0 = none)
            int     g_bindFrame = -1; // frame binding started (ignore that frame's click)
        }

        bool IsCapturingKeybind(ImGuiID id) { return g_bindingId == id; }
        bool IsAnyKeybindCapturing() { return g_bindingId != 0; }

        void BeginKeybindCapture(ImGuiID id)
        {
            g_bindingId = (g_bindingId == id) ? 0 : id;
            g_bindFrame = ImGui::GetFrameCount();
        }

        void CancelKeybindCapture() { g_bindingId = 0; }

        bool PollKeybindCapture(ImGuiID id, int* key)
        {
            if (g_bindingId != id || ImGui::GetFrameCount() <= g_bindFrame)
                return false;

            // Escape or Backspace clears the binding while capturing.
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            {
                g_bindingId = 0;
                if (*key != 0)
                {
                    *key = 0;
                    return true;
                }
                return false;
            }

            for (int i = 0; i < 5; ++i)
            {
                if (ImGui::IsMouseClicked(i))
                {
                    *key = 1000 + i;
                    g_bindingId = 0;
                    return true;
                }
            }

            for (int ki = (int)ImGuiKey_NamedKey_BEGIN; ki < (int)ImGuiKey_NamedKey_END; ++ki)
            {
                ImGuiKey k = (ImGuiKey)ki;
                if (k == ImGuiKey_MouseLeft || k == ImGuiKey_MouseRight ||
                    k == ImGuiKey_MouseMiddle || k == ImGuiMod_Ctrl ||
                    k == ImGuiMod_Shift || k == ImGuiMod_Alt || k == ImGuiMod_Super)
                    continue;
                if (ImGui::IsKeyPressed(k, false))
                {
                    *key = (int)k;
                    g_bindingId = 0;
                    return true;
                }
            }
            return false;
        }
    }

    bool IsCapturingKeybind() { return Internal::IsAnyKeybindCapturing(); }

    bool Keybind(const char* label, int* key, const char* desc, bool enabled)
    {
        ImGuiID id = ImGui::GetID(label);
        const Theme::Palette& p = Internal::Pal();
        float height = Internal::RowH(30.0f);

        ImRect rect = Internal::BeginRow(id, height);

        bool hovered = enabled && ImGui::IsItemHovered();
        float hov = Anim::GetBoolProgress(id ^ 0x51AB, hovered, 14.0f);
        Internal::DrawHoverWash(rect, hov);

        bool binding = Internal::IsCapturingKeybind(id);

        // Bind box on the right.
        const float boxW = 80.0f, boxH = 23.0f;
        ImRect box(ImVec2(rect.Max.x - boxW - 2.0f, rect.Min.y + (height - boxH) * 0.5f),
                   ImVec2(rect.Max.x - 2.0f, rect.Min.y + (height + boxH) * 0.5f));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        float pulse = binding ? (0.55f + 0.45f * std::sin(ImGui::GetTime() * 6.0f)) : 0.0f;
        ImU32 bg = Internal::LerpU32(p.elevatedBg, p.hoverBg, std::max(hov, pulse * 0.5f));
        if (!enabled)
            bg = Internal::WithAlpha(bg, 0.55f);
        dl->AddRectFilled(box.Min, box.Max, bg, 5.0f);
        ImU32 borderCol = binding ? Internal::WithAlpha(0xFFFFFF, 0.35f + pulse * 0.65f)
                                  : Internal::WithAlpha(p.border, enabled ? 1.0f : 0.5f);
        dl->AddRect(box.Min, box.Max, borderCol, 5.0f);

        std::string text = binding ? "..." : Internal::KeyName(*key);
        ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        dl->AddText(ImVec2(box.Min.x + (box.GetWidth() - ts.x) * 0.5f,
                           box.Min.y + (box.GetHeight() - ts.y) * 0.5f),
                    enabled ? (binding ? p.text : p.textSecondary) : p.textDisabled, text.c_str());

        ImRect labelRect(rect.Min, ImVec2(box.Min.x - 8.0f, rect.Max.y));
        Internal::DrawLabel(label, labelRect, enabled);

        bool changed = false;
        if (enabled && ImGui::IsItemClicked(ImGuiMouseButton_Left))
            Internal::BeginKeybindCapture(id);
        if (enabled && hovered && ImGui::IsItemClicked(ImGuiMouseButton_Right))
        {
            if (*key != 0)
            {
                *key = 0;
                changed = true;
            }
            Internal::CancelKeybindCapture();
        }

        // Capture poll for the active bind.
        if (binding && enabled)
        {
            if (Internal::PollKeybindCapture(id, key))
                changed = true;
        }
        else if (binding && !enabled)
        {
            Internal::CancelKeybindCapture();
        }

        if (desc && *desc)
            Tooltip(desc);
        return changed;
    }
}
