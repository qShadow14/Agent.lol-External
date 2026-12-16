#include "ComponentsInternal.hpp"
#include <algorithm>
#include <vector>

namespace UI
{
    bool NotificationsEnabled = true;
    bool TooltipsEnabled = true;

    // --- Tooltip -------------------------------------------------------------
    void Tooltip(const char* text)
    {
        if (!TooltipsEnabled || !text || !*text)
            return;
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            return;

        ImGuiID id = ImGui::GetCurrentContext()->LastItemData.ID;
        float prog = Anim::GetBoolProgress(id ^ 0x70017, true, 18.0f);

        const Theme::Palette& p = Internal::Pal();
        ImFont* font = Theme::FontSmall ? Theme::FontSmall : ImGui::GetFont();

        const float maxW = 240.0f;
        ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, maxW);
        float wrapW = std::min(ts.x, maxW);
        ImVec2 padding(10, 7);
        ImVec2 size(wrapW + padding.x * 2.0f, ts.y + padding.y * 2.0f);
        ImVec2 mouse = ImGui::GetIO().MousePos;
        ImVec2 pos(mouse.x + 14.0f, mouse.y + 16.0f);

        // Keep the tooltip inside the client area.
        ImVec2 winSize = ImGui::GetIO().DisplaySize;
        if (pos.x + size.x > winSize.x - 6.0f)
            pos.x = mouse.x - size.x - 12.0f;
        if (pos.y + size.y > winSize.y - 6.0f)
            pos.y = mouse.y - size.y - 12.0f;

        pos.y -= (1.0f - prog) * 3.0f;
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        fg->AddRectFilled(pos + ImVec2(0, 4), pos + size + ImVec2(0, 4),
                          Internal::WithAlpha(0x000000, prog * 0.35f), 7.0f);
        fg->AddRectFilled(pos, pos + size, Internal::WithAlpha(p.elevatedBg, prog * 0.97f), 7.0f);
        fg->AddRect(pos, pos + size, Internal::WithAlpha(p.border, prog), 7.0f);
        fg->AddText(font, font->FontSize, pos + padding,
                    Internal::WithAlpha(p.text, prog), text, nullptr, wrapW);
    }

    // --- Notifications ---------------------------------------------------------
    // Drawn straight onto the foreground draw list: no ImGui window is created,
    // so notifications can never steal focus/input or disturb window state.
    namespace
    {
        struct Notification
        {
            std::string title;
            std::string message;
            NotificationType type = NotificationType::Info;
            float age = 0.0f;
            float life = 3.6f;
        };
        std::vector<Notification> g_notifications;
        constexpr float kNotificationLife = 3.6f;
        constexpr float kNotificationFade = 0.35f;
        constexpr size_t kMaxVisible = 5;
    }

    void PushNotification(const char* title, const char* message, NotificationType type)
    {
        if (!NotificationsEnabled)
            return;
        Notification n;
        n.title = title ? title : "";
        n.message = message ? message : "";
        n.type = type;
        n.life = kNotificationLife;
        g_notifications.push_back(std::move(n));
        if (g_notifications.size() > kMaxVisible)
            g_notifications.erase(g_notifications.begin());
    }

    void RenderNotifications()
    {
        if (g_notifications.empty())
            return;

        const Theme::Palette& p = Internal::Pal();
        float dt = Anim::DeltaTime();

        for (auto& n : g_notifications)
            n.age += dt;
        g_notifications.erase(
            std::remove_if(g_notifications.begin(), g_notifications.end(),
                           [](const Notification& n) { return n.age >= n.life; }),
            g_notifications.end());
        if (g_notifications.empty())
            return;

        const float width = 288.0f;
        const float gap = 8.0f;
        const float margin = 14.0f;
        ImVec2 display = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetForegroundDrawList();

        ImFont* titleFont = Theme::FontSemibold ? Theme::FontSemibold : ImGui::GetFont();
        ImFont* smallFont = Theme::FontSmall ? Theme::FontSmall : ImGui::GetFont();

        // Newest notification sits closest to the bottom-right corner.
        float y = display.y - margin;
        for (int i = (int)g_notifications.size() - 1; i >= 0; --i)
        {
            const Notification& n = g_notifications[i];
            ImVec2 ts = ImGui::CalcTextSize(n.message.c_str(), nullptr, false, width - 52.0f);
            float h = 20.0f + ts.y + 22.0f;

            float enter = Anim::EaseOutCubic(std::clamp(n.age / 0.28f, 0.0f, 1.0f));
            float exitA = Anim::Enabled ? std::clamp((n.life - n.age) / kNotificationFade, 0.0f, 1.0f) : 1.0f;
            float alpha = std::min(enter, exitA);
            float slideX = (1.0f - enter) * 24.0f + (1.0f - exitA) * 16.0f;

            ImVec2 mx(display.x - margin + slideX, y);
            ImVec2 mn(display.x - margin - width + slideX, y - h);
            y -= h + gap;

            dl->AddRectFilled(mn + ImVec2(0, 3), mx + ImVec2(0, 3),
                              Internal::WithAlpha(0x000000, alpha * 0.40f), 8.0f);
            dl->AddRectFilled(mn, mx, Internal::WithAlpha(p.panelBg, alpha), 8.0f);
            dl->AddRect(mn, mx, Internal::WithAlpha(p.border, alpha), 8.0f);
            // Left accent bar (monochrome; brighter for success).
            ImU32 accent = (n.type == NotificationType::Warning) ? 0x9A9A9A : 0xFFFFFF;
            dl->AddRectFilled(ImVec2(mn.x, mn.y + 10.0f), ImVec2(mn.x + 3.0f, mx.y - 10.0f),
                              Internal::WithAlpha(accent, alpha), 1.5f);

            dl->AddText(titleFont, titleFont->FontSize, ImVec2(mn.x + 16.0f, mn.y + 11.0f),
                        Internal::WithAlpha(p.text, alpha), n.title.c_str());
            dl->AddText(smallFont, smallFont->FontSize, ImVec2(mn.x + 16.0f, mn.y + 32.0f),
                        Internal::WithAlpha(p.textSecondary, alpha),
                        n.message.c_str(), nullptr, width - 52.0f);
        }
    }
}
