#include "Navigation.hpp"
#include "Animation.hpp"
#include "Theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace UI::Navigation
{
    namespace
    {
        const TabDef kTabs[] = {
            { "home",      "Home",           "Dashboard & connection status", IconHome },
            { "combat",    "Combat",         "Aim assist & targeting", IconCombat },
            { "visuals",   "Visuals",        "ESP, overlays & effects", IconVisuals },
            { "movement",  "Movement",       "Speed, flight & physics", IconMovement },
            { "player",    "Players",        "Players in your server", IconPlayer },
            { "misc",      "Miscellaneous",  "Automation & utilities", IconMisc },
            { "settings",  "Settings",       "Appearance & behaviour", IconSettings },
            { "configs",   "Configurations", "Save & switch profiles", IconConfigs },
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

        void DrawIcon(TabIcon icon, ImVec2 c, float size, ImU32 col)
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            float s = size * 0.5f;
            float th = 1.6f;
            switch (icon)
            {
            case IconHome:
            {
                // House: roof + body + door.
                dl->AddLine(c + ImVec2(-s * 0.95f, 0.0f), c + ImVec2(0.0f, -s * 0.85f), col, th);
                dl->AddLine(c + ImVec2(0.0f, -s * 0.85f), c + ImVec2(s * 0.95f, 0.0f), col, th);
                dl->AddRect(c + ImVec2(-s * 0.62f, 0.0f), c + ImVec2(s * 0.62f, s * 0.8f), col, 1.5f, 0, th);
                dl->AddLine(c + ImVec2(0.0f, s * 0.3f), c + ImVec2(0.0f, s * 0.8f), col, th);
                break;
            }
            case IconPlayer:
            {
                // Head + shoulders.
                dl->AddCircle(c + ImVec2(0.0f, -s * 0.38f), s * 0.3f, col, 20, th);
                ImVec2 shoulders[13];
                for (int i = 0; i <= 12; ++i)
                {
                    float a = 3.14159f + (i / 12.0f) * 3.14159f;
                    shoulders[i] = c + ImVec2(std::cos(a) * s * 0.62f,
                                             s * 0.78f + std::sin(a) * s * 0.55f);
                }
                dl->AddPolyline(shoulders, 13, col, false, th);
                break;
            }
            case IconCombat:
            {
                // Crossed blades with guards.
                dl->AddLine(c + ImVec2(-s * 0.8f, -s * 0.85f), c + ImVec2(s * 0.55f, s * 0.5f), col, th);
                dl->AddLine(c + ImVec2(s * 0.8f, -s * 0.85f), c + ImVec2(-s * 0.55f, s * 0.5f), col, th);
                dl->AddLine(c + ImVec2(-s * 0.85f, s * 0.55f), c + ImVec2(-s * 0.35f, s * 0.85f), col, th);
                dl->AddLine(c + ImVec2(s * 0.85f, s * 0.55f), c + ImVec2(s * 0.35f, s * 0.85f), col, th);
                dl->AddCircleFilled(c + ImVec2(-s * 0.9f, s * 0.9f), 1.6f, col, 8);
                dl->AddCircleFilled(c + ImVec2(s * 0.9f, s * 0.9f), 1.6f, col, 8);
                break;
            }
            case IconVisuals:
            {
                // Crosshair: ring, four ticks and a center dot.
                dl->AddCircle(c, s * 0.58f, col, 24, th);
                dl->AddCircleFilled(c, 1.4f, col, 8);
                dl->AddLine(c + ImVec2(0.0f, -s), c + ImVec2(0.0f, -s * 0.58f), col, th);
                dl->AddLine(c + ImVec2(0.0f, s * 0.58f), c + ImVec2(0.0f, s), col, th);
                dl->AddLine(c + ImVec2(-s, 0.0f), c + ImVec2(-s * 0.58f, 0.0f), col, th);
                dl->AddLine(c + ImVec2(s * 0.58f, 0.0f), c + ImVec2(s, 0.0f), col, th);
                break;
            }
            case IconMovement:
            {
                // Speed lines with arrowhead.
                dl->AddLine(c + ImVec2(-s, -s * 0.45f), c + ImVec2(s * 0.35f, -s * 0.45f), col, th);
                dl->AddLine(c + ImVec2(-s * 0.75f, 0.0f), c + ImVec2(s * 0.65f, 0.0f), col, th);
                dl->AddLine(c + ImVec2(-s, s * 0.45f), c + ImVec2(s * 0.35f, s * 0.45f), col, th);
                ImVec2 head[3] = { c + ImVec2(s * 0.35f, -s * 0.7f), c + ImVec2(s, 0.0f), c + ImVec2(s * 0.35f, s * 0.7f) };
                dl->AddPolyline(head, 3, col, false, th);
                break;
            }
            case IconMisc:
            {
                // Wrench: open-end head + diagonal handle.
                const ImVec2 head = c + ImVec2(s * 0.30f, -s * 0.30f);
                const float r = s * 0.40f;
                const float gap = 0.72f;              // jaw opening (radians)
                const float gapCenter = -0.785398f;   // jaw faces up-right
                const float start = gapCenter + gap * 0.5f;
                const float sweep = 6.28318f - gap;
                ImVec2 arc[17];
                for (int i = 0; i <= 16; ++i)
                {
                    float a = start + sweep * (i / 16.0f);
                    arc[i] = head + ImVec2(std::cos(a), std::sin(a)) * r;
                }
                dl->AddPolyline(arc, 17, col, false, th);
                dl->AddLine(c + ImVec2(-s * 0.7f, s * 0.7f), head, col, th * 1.8f);
                break;
            }
            case IconSettings:
            {
                // Gear: toothed rim with a center hole.
                const float rim = s * 0.58f;      // radius where the teeth sit
                const float toothOut = s * 0.95f; // outer tooth radius
                for (int i = 0; i < 8; ++i)
                {
                    const float a = i / 8.0f * 6.28318f;
                    const float halfW = 0.16f;
                    ImVec2 tooth[4] = {
                        c + ImVec2(std::cos(a - halfW), std::sin(a - halfW)) * rim,
                        c + ImVec2(std::cos(a + halfW), std::sin(a + halfW)) * rim,
                        c + ImVec2(std::cos(a + halfW * 0.8f), std::sin(a + halfW * 0.8f)) * toothOut,
                        c + ImVec2(std::cos(a - halfW * 0.8f), std::sin(a - halfW * 0.8f)) * toothOut,
                    };
                    dl->AddConvexPolyFilled(tooth, 4, col);
                }
                dl->AddCircle(c, rim, col, 28, th);       // rim
                dl->AddCircle(c, s * 0.22f, col, 14, th); // center hole
                break;
            }
            case IconConfigs:
            {
                // Sliders.
                float ys[3] = { -s * 0.55f, 0.0f, s * 0.55f };
                float xs[3] = { s * 0.3f, -s * 0.25f, s * 0.45f };
                for (int i = 0; i < 3; ++i)
                {
                    dl->AddLine(c + ImVec2(-s, ys[i]), c + ImVec2(s, ys[i]), col, th);
                    dl->AddCircleFilled(c + ImVec2(xs[i], ys[i]), 2.6f, col, 12);
                }
                break;
            }
            default:
                break;
            }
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
            DrawIcon(tab.icon, center, 17.0f * (1.0f + selProg * 0.05f), iconCol);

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
