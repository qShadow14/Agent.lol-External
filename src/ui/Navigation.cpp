#include "Navigation.hpp"
#include "Animation.hpp"
#include "Theme.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace UI::Navigation
{
    namespace
    {
        const TabDef kTabs[] = {
            { "home",      "Home",           "Dashboard & connection status", Icons::Icon::House },
            { "combat",    "Combat",         "Aim assist & targeting",        Icons::Icon::Swords },
            { "visuals",   "Visuals",        "ESP, overlays & effects",       Icons::Icon::Eye },
            { "movement",  "Movement",       "Speed, flight & physics",       Icons::Icon::Move },
            { "player",    "Players",        "Players in your server",        Icons::Icon::Users },
            { "misc",      "Miscellaneous",  "Automation & utilities",        Icons::Icon::Wrench },
            { "settings",  "Settings",       "Appearance & behaviour",        Icons::Icon::Settings },
            { "configs",   "Configurations", "Save & switch profiles",        Icons::Icon::SlidersHorizontal },
        };
        constexpr int kTabCount = (int)(sizeof(kTabs) / sizeof(kTabs[0]));

        ImU32 FixCol(ImU32 c) { return (c >> 24) == 0 ? (c | 0xFF000000u) : c; }

        ImU32 WithA(ImU32 c, float a)
        {
            ImVec4 v = ImGui::ColorConvertU32ToFloat4(FixCol(c));
            v.w *= std::clamp(a, 0.0f, 1.0f);
            return ImGui::ColorConvertFloat4ToU32(v);
        }

        ImU32 LerpCol(ImU32 a, ImU32 b, float t)
        {
            ImVec4 ca = ImGui::ColorConvertU32ToFloat4(FixCol(a));
            ImVec4 cb = ImGui::ColorConvertU32ToFloat4(FixCol(b));
            t = std::clamp(t, 0.0f, 1.0f);
            return ImGui::ColorConvertFloat4ToU32({ ca.x + (cb.x - ca.x) * t,
                                                    ca.y + (cb.y - ca.y) * t,
                                                    ca.z + (cb.z - ca.z) * t,
                                                    ca.w + (cb.w - ca.w) * t });
        }

    }

    int TabCount() { return kTabCount; }

    const TabDef& GetTab(int index)
    {
        if (index < 0 || index >= kTabCount)
            index = 0;
        return kTabs[index];
    }

    int FindTab(const char* id)
    {
        if (!id)
            return -1;
        for (int i = 0; i < kTabCount; ++i)
            if (std::strcmp(kTabs[i].id, id) == 0)
                return i;
        return -1;
    }

    ImVec2 RenderTopbarNav(AppConfig& cfg, float barHeight)
    {
        const Theme::Palette& p = Theme::GetPalette();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float itemH = 34.0f;
        const float baseW = 34.0f;
        const float gap = 6.0f;
        float winW = ImGui::GetWindowSize().x;

        // Hover target persists until another item (or nothing) is hovered -
        // this hysteresis is what keeps the expanding pill from flickering.
        static int s_hover = -1;

        ImFont* labelFont = Theme::FontSemibold ? Theme::FontSemibold : ImGui::GetFont();

        // Animated widths: only the hovered item grows, neighbours slide aside.
        float labelW[kTabCount];
        float prog[kTabCount];
        float width[kTabCount];
        for (int i = 0; i < kTabCount; ++i)
        {
            ImGui::PushFont(labelFont);
            labelW[i] = ImGui::CalcTextSize(kTabs[i].label).x;
            ImGui::PopFont();
            prog[i] = Anim::GetBoolProgress(ImGui::GetID(kTabs[i].id) ^ 0xE991, i == s_hover, 16.0f);
            width[i] = baseW + (labelW[i] + 15.0f) * prog[i];
        }

        float total = gap * (kTabCount - 1);
        for (int i = 0; i < kTabCount; ++i)
            total += width[i];

        float y = (barHeight - itemH) * 0.5f;
        float x = (winW - total) * 0.5f;

        ImVec2 rectMin[kTabCount];
        ImVec2 rectMax[kTabCount];
        for (int i = 0; i < kTabCount; ++i)
        {
            rectMin[i] = ImVec2(x, y);
            rectMax[i] = ImVec2(x + width[i], y + itemH);
            x += width[i] + gap;
        }

        // Hover detection against the animated rects.
        ImVec2 mouse = ImGui::GetIO().MousePos;
        auto inside = [&](int i) {
            return mouse.x >= rectMin[i].x && mouse.x < rectMax[i].x &&
                   mouse.y >= rectMin[i].y && mouse.y < rectMax[i].y;
        };
        int cand = -1;
        for (int i = 0; i < kTabCount; ++i)
            if (inside(i))
                cand = i;
        if (cand >= 0)
            s_hover = cand;
        else if (s_hover >= 0 && !inside(s_hover))
            s_hover = -1;

        int selected = cfg.currentTab;
        if (selected < 0 || selected >= kTabCount)
            selected = 0;

        // Sliding underline tick: it rides along with the cursor while an icon
        // is hovered, stretching to the full width of the expanded pill (icon +
        // name), and glides back to the active tab once the cursor leaves.
        int tickTarget = (s_hover >= 0) ? s_hover : selected;
        float targetCenter = (rectMin[tickTarget].x + rectMax[tickTarget].x) * 0.5f;
        float targetW = (s_hover >= 0) ? std::max(width[tickTarget] - 6.0f, 14.0f) : 14.0f;
        float tickX = Anim::GetFloat(ImGui::GetID("tbTickX"), targetCenter, 15.0f, targetCenter);
        float tickW = Anim::GetFloat(ImGui::GetID("tbTickW"), targetW, 15.0f, targetW);
        dl->AddRectFilled(ImVec2(tickX - tickW * 0.5f, y + itemH + 7.0f),
                          ImVec2(tickX + tickW * 0.5f, y + itemH + 9.0f), p.text, 1.0f);

        for (int i = 0; i < kTabCount; ++i)
        {
            const TabDef& tab = kTabs[i];
            bool isSelected = (i == selected);
            float hov = prog[i];

            // Expanding hover pill.
            if (hov > 0.01f)
            {
                dl->AddRectFilled(rectMin[i], rectMax[i], WithA(p.elevatedBg, hov), 8.0f);
                dl->AddRect(rectMin[i], rectMax[i], WithA(p.border, hov), 8.0f);
            }

            float selProg = Anim::GetBoolProgress(ImGui::GetID(tab.id) ^ 0x5A17, isSelected, 13.0f);
            ImVec2 center(rectMin[i].x + baseW * 0.5f, y + itemH * 0.5f);
            ImU32 iconCol = LerpCol(p.textSecondary, p.text, std::max(selProg, hov));
            Icons::Draw(tab.icon, center, 17.0f * (1.0f + selProg * 0.05f), iconCol);

            // Label slides in with the pill, clipped while it grows.
            if (hov > 0.01f)
            {
                float textY = center.y - labelFont->FontSize * 0.5f;
                ImVec2 tp(rectMin[i].x + baseW - 4.0f, textY);
                ImVec4 clip(tp.x, textY, rectMax[i].x - 5.0f, textY + labelFont->FontSize);
                dl->AddText(labelFont, labelFont->FontSize, tp, WithA(p.text, hov),
                            tab.label, nullptr, 0.0f, &clip);
            }

            ImGui::SetCursorPos(rectMin[i]);
            ImGui::InvisibleButton(tab.id, ImVec2(width[i], itemH));
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !isSelected)
            {
                cfg.currentTab = i;
                Anim::NotifyTabChanged();
            }
        }

        return ImVec2(rectMin[0].x, rectMax[kTabCount - 1].x);
    }
}
