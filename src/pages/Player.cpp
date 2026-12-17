#include "Pages.hpp"
#include "imgui_internal.h"
#include "backend/PlayerRoster.hpp"
#include "ui/Animation.hpp"
#include "ui/Components.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // The roster itself lives in PlayerRoster (filled by the backend);
    // this page only renders it.

    // Page-local UI state (mock filters - not persisted).
    char     g_search[64] = "";
    int      g_selected = 0;
    float    g_maxDistance = 250.0f;
    uint32_t g_filters = 0x3; // Teammates | Enemies
    bool     g_nearbyOnly = false;
    int      g_nearbyKey = 0; // page-local hotkey for the filter above
    int      g_sort = 0;     // Distance / Name / Health

    ImU32 FixAlpha(ImU32 c) { return (c >> 24) == 0 ? (c | 0xFF000000u) : c; }

    bool ContainsFold(const char* haystack, const char* needle)
    {
        if (!needle || !*needle)
            return true;
        size_t n = std::strlen(needle);
        for (const char* h = haystack; *h; ++h)
        {
            size_t i = 0;
            while (i < n && h[i] &&
                   std::tolower((unsigned char)h[i]) == std::tolower((unsigned char)needle[i]))
                ++i;
            if (i == n)
                return true;
        }
        return false;
    }

    // Thin monochrome progress bar (health / armor).
    void StatBar(float value, float maxValue, float width)
    {
        const UI::Theme::Palette& p = UI::Theme::GetPalette();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        float h = 5.0f;
        float t = std::clamp(value / maxValue, 0.0f, 1.0f);
        dl->AddRectFilled(pos, pos + ImVec2(width, h), 0xFF262626, h * 0.5f);
        if (t > 0.0f)
            dl->AddRectFilled(pos, pos + ImVec2(width * t, h), p.text, h * 0.5f);
        ImGui::Dummy(ImVec2(width, h));
    }

    // Team pill is monochrome: filled for the first team, outlined for the other.
    void TeamPill(const char* team, ImVec2 pos)
    {
        const UI::Theme::Palette& p = UI::Theme::GetPalette();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 ts = ImGui::CalcTextSize(team);
        ImRect pill(pos, pos + ImVec2(ts.x + 12.0f, ts.y + 5.0f));
        bool filled = std::strcmp(team, "Alpha") == 0;
        if (filled)
        {
            dl->AddRectFilled(pill.Min, pill.Max, p.text, 3.0f);
            dl->AddText(pill.Min + ImVec2(6.0f, 2.0f), 0xFF0A0A0A, team);
        }
        else
        {
            dl->AddRect(pill.Min, pill.Max, p.border, 3.0f);
            dl->AddText(pill.Min + ImVec2(6.0f, 2.0f), p.textSecondary, team);
        }
    }
}

void RenderPlayerTab(AppConfig& cfg)
{
    const UI::Theme::Palette& p = UI::Theme::GetPalette();
    (void)cfg;
    UI::BeginTab("player");

    // The roster is filled by the backend (PlayerRoster::Add / Remove).
    const std::vector<PlayerRoster::Entry>& players = PlayerRoster::All();

    // Apply search / distance filters and sorting to the roster.
    std::vector<int> order;
    for (int i = 0; i < (int)players.size(); ++i)
    {
        if (!ContainsFold(players[i].name.c_str(), g_search))
            continue;
        if (players[i].distance > g_maxDistance)
            continue;
        if (g_nearbyOnly && players[i].distance > 50.0f)
            continue;
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&players](int a, int b) {
        switch (g_sort)
        {
        case 1: return players[a].name < players[b].name;
        case 2: return players[a].health < players[b].health;
        default: return players[a].distance < players[b].distance;
        }
    });
    if (g_selected >= (int)players.size())
        g_selected = 0;

    // ======================= Roster =======================
    if (UI::BeginSection("Players", "Everyone in your server"))
    {
        float availW = ImGui::GetContentRegionAvail().x;
        float inputW = availW - 96.0f;
        ImGui::SetNextItemWidth(inputW);
        ImGui::InputTextWithHint("##search", "Search players...", g_search, sizeof(g_search));
        ImGui::SameLine();
        char countBuf[32];
        std::snprintf(countBuf, sizeof(countBuf), "%d / %d", (int)order.size(), (int)players.size());
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "%s", countBuf);

        ImGui::Spacing();
        UI::Separator();
        ImGui::Spacing();

        for (int idx : order)
        {
            const PlayerRoster::Entry& pl = players[idx];
            bool selected = (idx == g_selected);
            ImVec2 rowPos = ImGui::GetCursorScreenPos();
            float rowH = 34.0f;
            ImRect row(rowPos, rowPos + ImVec2(availW, rowH));
            ImGui::InvisibleButton((std::string("##pl") + pl.name).c_str(), row.GetSize());
            bool hov = ImGui::IsItemHovered();
            float hovA = UI::Anim::GetBoolProgress(ImGui::GetID(("plhov" + std::string(pl.name)).c_str()), hov, 16.0f);
            float selA = UI::Anim::GetBoolProgress(ImGui::GetID(("plsel" + std::string(pl.name)).c_str()), selected, 16.0f);

            ImDrawList* dl = ImGui::GetWindowDrawList();
            float wash = std::max(hovA * 0.04f, selA * 0.07f);
            if (wash > 0.003f)
                dl->AddRectFilled(row.Min + ImVec2(0, 1), row.Max - ImVec2(0, 1),
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, wash)), 6.0f);
            if (selA > 0.01f)
                dl->AddRectFilled(ImVec2(row.Min.x + 1.0f, row.Min.y + 8.0f),
                                  ImVec2(row.Min.x + 3.0f, row.Max.y - 8.0f),
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, selA)), 1.0f);

            // Name only - no avatar or stat icons in the roster.
            ImFont* semi = UI::Theme::FontSemibold ? UI::Theme::FontSemibold : ImGui::GetFont();
            dl->AddText(semi, semi->FontSize, row.Min + ImVec2(14.0f, (rowH - semi->FontSize) * 0.5f),
                        p.text, pl.name.c_str());

            if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                g_selected = idx;

            ImGui::SetCursorScreenPos(rowPos + ImVec2(0, rowH + 2.0f));
        }
        if (order.empty())
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "No players match your filters.");
    }
    UI::EndSection();

    UI::NextColumn();

    // ======================= Details =======================
    if (UI::BeginSection("Details", "Selected player"))
    {
        if (players.empty())
        {
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled),
                               "Roster is empty - waiting for the backend.");
        }
        else
        {
            const PlayerRoster::Entry& pl = players[g_selected];
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 pos = ImGui::GetCursorScreenPos();

            // Name + team pill - no avatar icon.
            ImFont* title = UI::Theme::FontTitle ? UI::Theme::FontTitle : ImGui::GetFont();
            dl->AddText(title, title->FontSize, pos, p.text, pl.name.c_str());
            float nameW = title->CalcTextSizeA(title->FontSize, FLT_MAX, 0.0f, pl.name.c_str()).x;
            TeamPill(pl.team.c_str(), pos + ImVec2(nameW + 10.0f, 6.0f));
            ImGui::Dummy(ImVec2(0, title->FontSize + 6.0f));

            ImGui::Spacing();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textSecondary), "Health");
            ImGui::SameLine();
            char hp[32];
            std::snprintf(hp, sizeof(hp), "%.0f / 100", pl.health);
            float right = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(hp).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + right);
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.text), "%s", hp);
            StatBar(pl.health, 100.0f, ImGui::GetContentRegionAvail().x);

            ImGui::Spacing();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textSecondary), "Armor");
            ImGui::SameLine();
            char ar[32];
            std::snprintf(ar, sizeof(ar), "%.0f / 100", pl.armor);
            right = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(ar).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + right);
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.text), "%s", ar);
            StatBar(pl.armor, 100.0f, ImGui::GetContentRegionAvail().x);

            ImGui::Spacing();
            UI::Separator();
            ImGui::Spacing();

            char dist[32], ping[32];
            std::snprintf(dist, sizeof(dist), "%.1f m", pl.distance);
            std::snprintf(ping, sizeof(ping), "%d ms", pl.ping);
            auto infoRow = [&](const char* label, const char* value) {
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textSecondary), "%s", label);
                ImGui::SameLine();
                float r = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(value).x;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + r);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.text), "%s", value);
            };
            infoRow("Weapon", pl.weapon.c_str());
            infoRow("Distance", dist);
            infoRow("Ping", ping);
            infoRow("Position", "Vector3 (mock)");

            ImGui::Spacing();
            float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
            if (UI::Button("Spectate", ImVec2(bw, 30.0f), true))
                UI::PushNotification("Spectate", "Backend required - UI only.", UI::NotificationType::Warning);
            ImGui::SameLine();
            if (UI::Button("Copy Name", ImVec2(bw, 30.0f), false))
            {
                ImGui::SetClipboardText(pl.name.c_str());
                UI::PushNotification("Copied", pl.name.c_str(), UI::NotificationType::Success);
            }
        }
    }
    UI::EndSection();

    // ======================= Filters =======================
    if (UI::BeginSection("Filters", "Narrow down the list"))
    {
        UI::Slider("Max Distance", &g_maxDistance, 0.0f, 250.0f, "%.0f m");
        UI::MultiDropdown("Show", &g_filters, { "Teammates", "Enemies", "Knocked", "Bots" });
        UI::Toggle("Nearby Only", &g_nearbyOnly, &g_nearbyKey, "Only players within 50 m");
        UI::Dropdown("Sort By", &g_sort, { "Distance", "Name", "Health" });
        ImGui::Spacing();
        if (UI::Button("Reset Filters", ImVec2(ImGui::GetContentRegionAvail().x, 28.0f), false))
        {
            g_search[0] = 0;
            g_maxDistance = 250.0f;
            g_filters = 0x3;
            g_nearbyOnly = false;
            g_sort = 0;
            UI::PushNotification("Filters reset", "Player list restored to defaults.", UI::NotificationType::Info);
        }
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled),
                           "Roster is filled by the backend (PlayerRoster::Add / Remove).");
    }
    UI::EndSection();

    UI::EndTab();
}
