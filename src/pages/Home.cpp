#include "Pages.hpp"
#include "imgui_internal.h"
#include "ui/Animation.hpp"
#include "ui/AuthOverlay.hpp"
#include "ui/Components.hpp"
#include "ui/Navigation.hpp"
#include "ui/Theme.hpp"

#include <cmath>

namespace
{
    ImU32 FixAlpha(ImU32 c) { return (c >> 24) == 0 ? (c | 0xFF000000u) : c; }

    // Label on the left, value right-aligned - used for the info rows.
    void InfoRow(const char* label, const char* value, ImU32 valueColor)
    {
        const UI::Theme::Palette& p = UI::Theme::GetPalette();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textSecondary), "%s", label);
        ImGui::SameLine();
        float right = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(value).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + right);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(FixAlpha(valueColor)), "%s", value);
    }

    // Large connection card: pulsing dot, title, state and a "UI ONLY" chip.
    void StatusCard(const char* title, const char* state, const char* chip, bool online)
    {
        const UI::Theme::Palette& p = UI::Theme::GetPalette();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        float h = 72.0f;
        ImRect card(pos, pos + ImVec2(w, h));
        dl->AddRectFilled(card.Min, card.Max, p.elevatedBg, 8.0f);
        dl->AddRect(card.Min, card.Max, p.border, 8.0f);

        ImVec2 dot(card.Min.x + 26.0f, card.Min.y + h * 0.5f);
        float t = UI::Anim::Enabled ? (0.5f + 0.5f * std::sin(ImGui::GetTime() * 2.2f)) : 1.0f;
        ImVec4 ring = ImGui::ColorConvertU32ToFloat4(online ? p.text : p.textSecondary);
        ring.w = 0.10f + 0.16f * t;
        dl->AddCircle(dot, 10.0f, ImGui::ColorConvertFloat4ToU32(ring), 24, 1.5f);
        dl->AddCircleFilled(dot, 4.0f, online ? p.text : p.textSecondary, 16);

        ImFont* small = UI::Theme::FontSmall ? UI::Theme::FontSmall : ImGui::GetFont();
        ImFont* big = UI::Theme::FontSemibold ? UI::Theme::FontSemibold : ImGui::GetFont();
        dl->AddText(small, small->FontSize, card.Min + ImVec2(48.0f, 15.0f), p.textSecondary, title);
        dl->AddText(big, big->FontSize, card.Min + ImVec2(48.0f, 33.0f),
                    online ? p.text : p.textDisabled, state);

        if (chip && *chip)
        {
            ImVec2 ts = ImGui::CalcTextSize(chip);
            ImRect pill(card.Max - ImVec2(ts.x + 22.0f, 16.0f + ts.y + 5.0f),
                        card.Max - ImVec2(12.0f, 16.0f));
            dl->AddRectFilled(pill.Min, pill.Max, p.panelBg, 3.0f);
            dl->AddRect(pill.Min, pill.Max, p.border, 3.0f);
            dl->AddText(pill.Min + ImVec2(6.0f, 2.5f), p.textSecondary, chip);
        }

        ImGui::Dummy(ImVec2(w, h));
    }
}

void RenderHomeTab(AppConfig& cfg, IBackend& backend)
{
    const UI::Theme::Palette& p = UI::Theme::GetPalette();
    BackendStatus status = backend.GetStatus();
    UI::BeginTab("home");

    if (UI::BeginSection("Roblox", "Client connection"))
    {
        // Live attach state from the backend: it opens a handle to the
        // Roblox process and reports attached / unattached below.
        const bool attached = status.connected;
        StatusCard("Roblox client", attached ? "Attached" : "Unattached",
                   attached ? "ATTACHED" : "UNATTACHED", attached);
        ImGui::Spacing();
        InfoRow("State", attached ? "Roblox client attached" : "Roblox client unattached",
                attached ? p.text : p.textSecondary);
        InfoRow("Server", attached ? "Connected" : "None", p.textDisabled);
        InfoRow("Region", "Hidden", p.textDisabled);
        InfoRow("Latency", "0 ms", p.textDisabled);
        ImGui::Spacing();
        UI::Separator();
        ImGui::Spacing();
        if (UI::Button(attached ? "Disconnect from Roblox" : "Connect to Roblox",
                       ImVec2(ImGui::GetContentRegionAvail().x, 30.0f), true))
        {
            if (attached)
            {
                backend.Disconnect();
                UI::PushNotification("Roblox", "Detached from Roblox.",
                                     UI::NotificationType::Info);
            }
            else if (backend.Connect())
            {
                UI::PushNotification("Roblox", "Agent.lol External Attached",
                                     UI::NotificationType::Success);
            }
            else
            {
                const BackendStatus st = backend.GetStatus();
                UI::PushNotification("Roblox", st.detail.c_str(),
                                     UI::NotificationType::Warning);
            }
        }
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "%s",
                           status.detail.c_str());
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled),
                           "Opens a handle to RobloxPlayerBeta.exe - nothing is injected.");
    }
    UI::EndSection();

    UI::NextColumn();

    if (UI::BeginSection("Backend", "Service status"))
    {
        StatusCard("agent.lol service", status.connected ? "Online" : "Offline", "MOCK", status.connected);
        ImGui::Spacing();
        InfoRow("Service", status.label.c_str(), p.textSecondary);
        InfoRow("Detail", status.detail.c_str(), p.textDisabled);
        ImGui::Spacing();
        UI::Separator();
        ImGui::Spacing();
        if (UI::Button("Retry Connection", ImVec2(ImGui::GetContentRegionAvail().x, 30.0f), false))
        {
            const bool ok = backend.Connect();
            const BackendStatus st = backend.GetStatus();
            UI::PushNotification(ok ? "Connected" : "Not connected", st.detail.c_str(),
                                 ok ? UI::NotificationType::Success : UI::NotificationType::Warning);
        }
    }
    UI::EndSection();

    if (UI::BeginSection("Session", "Account"))
    {
        InfoRow("User", cfg.streamerMode ? "hidden" : UI::Auth::CurrentUser(), p.text);
        InfoRow("Plan", "Premium", p.text);
        InfoRow("Stream mode", cfg.streamerMode ? "On" : "Off", cfg.streamerMode ? p.text : p.textDisabled);
        ImGui::Spacing();
        UI::Toggle("Streamer Mode", &cfg.streamerMode, &cfg.hotkeys[Bind::StreamerMode], "Hide account details on stream");
        ImGui::Spacing();
        if (UI::Button("Log Out", ImVec2(ImGui::GetContentRegionAvail().x, 28.0f), false))
        {
            UI::Auth::LogOut();
            UI::PushNotification("Signed out", "You have been logged out.", UI::NotificationType::Info);
        }
    }
    UI::EndSection();

    if (UI::BeginSection("Quick Actions"))
    {
        float w = ImGui::GetContentRegionAvail().x;
        int playerTab = UI::Navigation::FindTab("player");
        int settingsTab = UI::Navigation::FindTab("settings");
        int configsTab = UI::Navigation::FindTab("configs");
        if (UI::Button("Open Player List", ImVec2(w, 30.0f), false) && playerTab >= 0)
        {
            cfg.currentTab = playerTab;
            UI::Anim::NotifyTabChanged();
        }
        if (UI::Button("Open Settings", ImVec2(w, 30.0f), false) && settingsTab >= 0)
        {
            cfg.currentTab = settingsTab;
            UI::Anim::NotifyTabChanged();
        }
        if (UI::Button("Manage Configurations", ImVec2(w, 30.0f), false) && configsTab >= 0)
        {
            cfg.currentTab = configsTab;
            UI::Anim::NotifyTabChanged();
        }
    }
    UI::EndSection();

    UI::EndTab();
}
