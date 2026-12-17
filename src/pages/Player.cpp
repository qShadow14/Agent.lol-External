#include "Pages.hpp"
#include "imgui_internal.h"
#include "ui/Animation.hpp"
#include "ui/Components.hpp"
#include "ui/Icons.hpp"
#include "ui/Theme.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // ---- Mock server data (frontend only) ---------------------------------
    // Replace with a backend feed later: same fields, filled from the game.
    // Players can also be added manually from the roster's Add Player form.
    struct MockPlayer
    {
        std::string name;
        std::string team;
        std::string weapon;
        float health;
        float armor;
        float distance;
        int   ping;
    };

    std::vector<MockPlayer> MakeDefaultRoster()
    {
        return {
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
    }

    // Mutable roster: the defaults plus any players added from the UI.
    std::vector<MockPlayer> g_players = MakeDefaultRoster();

    // Page-local UI state (mock filters - not persisted).
    char     g_search[64] = "";
    int      g_selected = 0;
    float    g_maxDistance = 250.0f;
    uint32_t g_filters = 0x3; // Teammates | Enemies
    bool     g_nearbyOnly = false;
    int      g_nearbyKey = 0; // page-local hotkey for the filter above
    int      g_sort = 0;     // Distance / Name / Health

    // "Add Player" form state.
    bool  g_showAdd = false;
    char  g_newName[40] = "";
    int   g_newTeam = 0;     // index into the team options
    int   g_newWeapon = 0;   // index into the weapon options
    float g_newHealth = 100.0f;
    float g_newArmor = 0.0f;
    float g_newDistance = 10.0f;
    int   g_newPing = 20;

    // Removes a player from the roster and keeps the selection valid.
    void RemovePlayer(int index)
    {
        if (index < 0 || index >= (int)g_players.size())
            return;
        const std::string name = g_players[index].name;
        g_players.erase(g_players.begin() + index);
        if (g_players.empty())
            g_selected = 0;
        else if (g_selected >= (int)g_players.size())
            g_selected = (int)g_players.size() - 1;
        else if (g_selected > index)
            g_selected -= 1;
        UI::PushNotification("Player removed", name.c_str(), UI::NotificationType::Info);
    }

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

    // Apply search / distance filters and sorting to the roster.
    std::vector<int> order;
    for (int i = 0; i < (int)g_players.size(); ++i)
    {
        if (!ContainsFold(g_players[i].name.c_str(), g_search))
            continue;
        if (g_players[i].distance > g_maxDistance)
            continue;
        if (g_nearbyOnly && g_players[i].distance > 50.0f)
            continue;
        order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [](int a, int b) {
        switch (g_sort)
        {
        case 1: return g_players[a].name < g_players[b].name;
        case 2: return g_players[a].health < g_players[b].health;
        default: return g_players[a].distance < g_players[b].distance;
        }
    });
    if (g_selected >= (int)g_players.size())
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
        std::snprintf(countBuf, sizeof(countBuf), "%d / %d", (int)order.size(), (int)g_players.size());
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "%s", countBuf);

        ImGui::Spacing();
        UI::Separator();
        ImGui::Spacing();

        // ---- Add Player form -------------------------------------------
        if (UI::Button(g_showAdd ? "Close Add Player" : "Add Player",
                       ImVec2(availW, 26.0f), false))
            g_showAdd = !g_showAdd;

        if (g_showAdd)
        {
            static const std::vector<const char*> teamOpts = { "Alpha", "Bravo" };
            static const std::vector<const char*> weaponOpts = {
                "Assault Rifle", "Shotgun", "SMG", "Sniper", "Pistol", "Knife", "LMG"
            };

            ImGui::Spacing();
            ImGui::SetNextItemWidth(availW);
            ImGui::InputTextWithHint("##newname", "Player name...", g_newName, sizeof(g_newName));
            UI::Dropdown("Team", &g_newTeam, teamOpts);
            UI::Dropdown("Weapon", &g_newWeapon, weaponOpts);
            UI::Slider("Health", &g_newHealth, 0.0f, 100.0f, "%.0f");
            UI::Slider("Armor", &g_newArmor, 0.0f, 100.0f, "%.0f");
            UI::Slider("Distance", &g_newDistance, 0.0f, 250.0f, "%.1f m");
            UI::SliderInt("Ping", &g_newPing, 0, 300, "%d ms");
            ImGui::Spacing();
            float halfW = (availW - 8.0f) * 0.5f;
            if (UI::Button("Add", ImVec2(halfW, 28.0f), true) && g_newName[0])
            {
                MockPlayer np;
                np.name = g_newName;
                np.team = teamOpts[g_newTeam];
                np.weapon = weaponOpts[g_newWeapon];
                np.health = g_newHealth;
                np.armor = g_newArmor;
                np.distance = g_newDistance;
                np.ping = g_newPing;
                g_players.push_back(np);
                g_selected = (int)g_players.size() - 1;
                g_newName[0] = 0;
                g_showAdd = false;
                UI::PushNotification("Player added", np.name.c_str(), UI::NotificationType::Success);
            }
            ImGui::SameLine();
            if (UI::Button("Reset", ImVec2(halfW, 28.0f), false))
            {
                g_newName[0] = 0;
                g_newTeam = 0;
                g_newWeapon = 0;
                g_newHealth = 100.0f;
                g_newArmor = 0.0f;
                g_newDistance = 10.0f;
                g_newPing = 20;
            }
            ImGui::Spacing();
            UI::Separator();
            ImGui::Spacing();
        }

        int pendingDelete = -1;
        for (int idx : order)
        {
            const MockPlayer& pl = g_players[idx];
            bool selected = (idx == g_selected);
            ImVec2 rowPos = ImGui::GetCursorScreenPos();
            float rowH = 34.0f;
            ImRect row(rowPos, rowPos + ImVec2(availW, rowH));
            const float delW = 22.0f;
            // Row hit area stops short of the remove button so the two never
            // fight over the same click.
            ImGui::InvisibleButton((std::string("##pl") + pl.name).c_str(),
                                   ImVec2(availW - delW - 6.0f, rowH));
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

            // Per-row remove button (Lucide trash), revealed on row hover.
            ImGui::SetCursorScreenPos(ImVec2(row.Max.x - delW - 4.0f,
                                            row.Min.y + (rowH - delW) * 0.5f));
            ImGui::InvisibleButton((std::string("##pldel") + pl.name).c_str(), ImVec2(delW, delW));
            const bool delHov = ImGui::IsItemHovered();
            const float delA = UI::Anim::GetBoolProgress(
                ImGui::GetID(("pldel" + std::string(pl.name)).c_str()), hov || delHov, 16.0f);
            const ImU32 delCol = ImGui::ColorConvertFloat4ToU32(
                ImVec4(1, 1, 1, delHov ? 1.0f : delA * 0.5f));
            UI::Icons::Draw(UI::Icons::Icon::Trash,
                            ImVec2(row.Max.x - delW * 0.5f - 4.0f, row.Min.y + rowH * 0.5f),
                            13.0f, delCol);
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
                pendingDelete = idx;

            ImGui::SetCursorScreenPos(rowPos + ImVec2(0, rowH + 2.0f));
        }
        if (pendingDelete >= 0)
            RemovePlayer(pendingDelete);
        if (order.empty())
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled), "No players match your filters.");
    }
    UI::EndSection();

    UI::NextColumn();

    // ======================= Details =======================
    if (UI::BeginSection("Details", "Selected player"))
    {
        if (g_players.empty())
        {
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(p.textDisabled),
                               "Roster is empty - add a player in the list.");
        }
        else
        {
            const MockPlayer& pl = g_players[g_selected];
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

            ImGui::Spacing();
            if (UI::Button("Remove Player", ImVec2(ImGui::GetContentRegionAvail().x, 28.0f), false))
                RemovePlayer(g_selected);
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
                           "Roster is local - mock defaults plus players you add above.");
    }
    UI::EndSection();

    UI::EndTab();
}
