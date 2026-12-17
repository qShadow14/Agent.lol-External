#include "Pages.hpp"
#include "imgui_internal.h"
#include "ui/Animation.hpp"
#include "ui/Components.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    // ---- Mock server data (frontend only) ---------------------------------
    // Replace with a backend feed later: same fields, filled from the game.
    struct MockPlayer
    {
        const char* name;
        const char* team;
        const char* weapon;
        float health;
        float armor;
        float distance;
        int   ping;
    };

    const MockPlayer kPlayers[] = {
        { "NovaZaid",   "Alpha", "Assault Rifle", 100.0f, 50.0f, 12.4f, 23 },
        { "blitzed_kid","Bravo", "Shotgun",         78.0f,  0.0f, 23.1f, 41 },
        { "0xLunar",    "Alpha", "SMG",             95.0f, 25.0f, 31.7f, 18 },
        { "Kxriu",      "Bravo", "Sniper",          54.0f,  0.0f, 44.2f, 66 },
        { "mira.exe",   "Alpha", "Pistol",         100.0f, 75.0f,  8.9f, 12 },
        { "saintvic",   "Bravo", "Assault Rifle",   31.0f,  0.0f, 57.8f, 87 },
        { "gl1tch",     "Alpha", "Knife",           88.0f, 10.0f, 19.6f, 33 },
        { "plutoniium", "Bravo", "LMG",             67.0f, 50.0f, 36.3f, 52 },
        { "zenn_",      "Alpha", "Shotgun",        100.0f, 25.0f,  5.2f,  9 },
        { "vyrl",       "Bravo", "SMG",             42.0f,  0.0f, 61.5f, 91 },
        { "noire",      "Alpha", "Sniper",          91.0f, 50.0f, 27.8f, 29 },
        { "wraith_01",  "Bravo", "Pistol",          15.0f,  0.0f, 49.9f, 73 },
    };
    constexpr int kPlayerCount = (int)(sizeof(kPlayers) / sizeof(kPlayers[0]));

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

    // Apply search / distance filters and sorting to the mock roster.
    std::vector<int> order;
    for (int i = 0; i < kPlayerCount; ++i)
    {
        if (!ContainsFold(kPlayers[i].name, g_search))
            continue;
        if (kPlayers[i].distance > g_maxDistance)
            continue;
        if (g_nearbyOnly && kPlayers[i].distance > 50.0f)
            continue;
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [](int a, int b) {
        switch (g_sort)
        {
        case 1: return std::strcmp(kPlayers[a].name, kPlayers[b].name) < 0;
        case 2: return kPlayers[a].health < kPlayers[b].health;
        default: return kPlayers[a].distance < kPlayers[b].distance;
        }
    });
    if (g_selected >= kPlayerCount)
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
        std::snprintf(countBuf, sizeof(countBuf), "%d / %d", (int)order.size(), kPlayerCount);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "%s", countBuf);

        ImGui::Spacing();
        UI::Separator();
        ImGui::Spacing();

        for (int idx : order)
        {
            const MockPlayer& pl = kPlayers[idx];
            bool selected = (idx == g_selected);
            ImVec2 rowPos = ImGui::GetCursorScreenPos();
            float rowH = 46.0f;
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

            // Avatar: rounded square with the first letter.
            ImRect av(row.Min + ImVec2(10.0f, 9.0f), row.Min + ImVec2(38.0f, 37.0f));
            dl->AddRectFilled(av.Min, av.Max, p.elevatedBg, 6.0f);
            dl->AddRect(av.Min, av.Max, p.border, 6.0f);
            char initial[2] = { (char)std::toupper((unsigned char)pl.name[0]), 0 };
            ImVec2 is = ImGui::CalcTextSize(initial);
            dl->AddText(av.Min + (av.GetSize() - is) * 0.5f, p.text, initial);

            // Name + team/weapon line.
            ImFont* semi = UI::Theme::FontSemibold ? UI::Theme::FontSemibold : ImGui::GetFont();
            ImFont* small = UI::Theme::FontSmall ? UI::Theme::FontSmall : ImGui::GetFont();
            dl->AddText(semi, semi->FontSize, row.Min + ImVec2(48.0f, 6.0f), p.text, pl.name);
            char sub[64];
            std::snprintf(sub, sizeof(sub), "%s  ·  %s", pl.team, pl.weapon);
            dl->AddText(small, small->FontSize, row.Min + ImVec2(48.0f, 26.0f), p.textSecondary, sub);

            // Distance (right) + health bar under it.
            char dist[32];
            std::snprintf(dist, sizeof(dist), "%.1f m", pl.distance);
            ImVec2 ds = ImGui::CalcTextSize(dist);
            dl->AddText(ImVec2(row.Max.x - 12.0f - ds.x, row.Min.y + 6.0f), p.textSecondary, dist);

            float barW = 70.0f;
            float t = std::clamp(pl.health / 100.0f, 0.0f, 1.0f);
            ImVec2 barPos(row.Max.x - 12.0f - barW, row.Min.y + 28.0f);
            dl->AddRectFilled(barPos, barPos + ImVec2(barW, 5.0f), 0xFF262626, 2.5f);
            if (t > 0.0f)
                dl->AddRectFilled(barPos, barPos + ImVec2(barW * t, 5.0f),
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(1, 1, 1, 0.85f)), 2.5f);
            char hp[16];
            std::snprintf(hp, sizeof(hp), "%.0f", pl.health);
            ImVec2 hs = ImGui::CalcTextSize(hp);
            dl->AddText(ImVec2(barPos.x - 8.0f - hs.x, row.Min.y + 24.0f), p.textDisabled, hp);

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
        const MockPlayer& pl = kPlayers[g_selected];
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 pos = ImGui::GetCursorScreenPos();

        // Big avatar + name + team.
        ImRect av(pos, pos + ImVec2(42.0f, 42.0f));
        dl->AddRectFilled(av.Min, av.Max, p.elevatedBg, 8.0f);
        dl->AddRect(av.Min, av.Max, p.border, 8.0f);
        char initial[2] = { (char)std::toupper((unsigned char)pl.name[0]), 0 };
        ImVec2 is = ImGui::CalcTextSize(initial);
        dl->AddText(av.Min + (av.GetSize() - is) * 0.5f, p.text, initial);

        ImFont* title = UI::Theme::FontTitle ? UI::Theme::FontTitle : ImGui::GetFont();
        dl->AddText(title, title->FontSize, pos + ImVec2(52.0f, 2.0f), p.text, pl.name);
        TeamPill(pl.team, pos + ImVec2(52.0f + ImGui::CalcTextSize(pl.name).x * 1.35f + 10.0f, 8.0f));
        ImGui::Dummy(ImVec2(0, 46.0f));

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
        infoRow("Weapon", pl.weapon);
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
            ImGui::SetClipboardText(pl.name);
            UI::PushNotification("Copied", pl.name, UI::NotificationType::Success);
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
                           "Roster data is mock - UI only, no game connection.");
    }
    UI::EndSection();

    UI::EndTab();
}
