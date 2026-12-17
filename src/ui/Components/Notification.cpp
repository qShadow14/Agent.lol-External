#include "ComponentsInternal.hpp"
#include "ui/NotificationHost.hpp"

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
    // Toasts live in a desktop companion window (top-right of the primary
    // screen) so they stay visible outside the app - see NotificationHost.*.
    void PushNotification(const char* title, const char* message, NotificationType type)
    {
        if (!NotificationsEnabled)
            return;
        NotificationHost::Push(title, message, type);
    }
}
